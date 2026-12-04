/* GStreamer unit tests for decodebin3
 *
 * Copyright (C) 2026 Collabora Ltd.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 * License along with this library; if not, write to the
 * Free Software Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 */

#ifdef HAVE_CONFIG_H
# include <config.h>
#endif

#include <gst/check/gstcheck.h>

#define TEST_CAPS "video/x-test"

static GstStaticPadTemplate srctemplate = GST_STATIC_PAD_TEMPLATE ("src",
    GST_PAD_SRC, GST_PAD_ALWAYS, GST_STATIC_CAPS (TEST_CAPS));
static GstStaticPadTemplate sinktemplate = GST_STATIC_PAD_TEMPLATE ("sink",
    GST_PAD_SINK, GST_PAD_ALWAYS, GST_STATIC_CAPS (TEST_CAPS));

typedef struct
{
  GMutex lock;
  GCond cond;

  GstPad *srcpad;               /* feeds decodebin3 */
  GstPad *sinkpad;              /* receives decodebin3 output */

  /* Output side */
  gboolean blocked;             /* chain function is blocked */
  gboolean release;             /* let the chain function return */
  guint n_stream_start;
  gchar *stream_id;

  /* Upstream side */
  guint n_qos;
} QosTest;

static QosTest qtest;

static GstFlowReturn
sink_chain (GstPad * pad, GstObject * parent, GstBuffer * buf)
{
  g_mutex_lock (&qtest.lock);
  qtest.blocked = TRUE;
  g_cond_broadcast (&qtest.cond);
  while (!qtest.release)
    g_cond_wait (&qtest.cond, &qtest.lock);
  qtest.blocked = FALSE;
  g_mutex_unlock (&qtest.lock);

  gst_buffer_unref (buf);
  return GST_FLOW_OK;
}

static gboolean
sink_event (GstPad * pad, GstObject * parent, GstEvent * event)
{
  if (GST_EVENT_TYPE (event) == GST_EVENT_STREAM_START) {
    const gchar *stream_id;

    gst_event_parse_stream_start (event, &stream_id);
    g_mutex_lock (&qtest.lock);
    /* Count stream changes, the same stream-start can be sent again */
    if (g_strcmp0 (stream_id, qtest.stream_id)) {
      g_free (qtest.stream_id);
      qtest.stream_id = g_strdup (stream_id);
      qtest.n_stream_start++;
    }
    g_cond_broadcast (&qtest.cond);
    g_mutex_unlock (&qtest.lock);
  }
  return gst_pad_event_default (pad, parent, event);
}

static gboolean
src_event (GstPad * pad, GstObject * parent, GstEvent * event)
{
  if (GST_EVENT_TYPE (event) == GST_EVENT_QOS) {
    g_mutex_lock (&qtest.lock);
    qtest.n_qos++;
    g_mutex_unlock (&qtest.lock);
  }
  gst_event_unref (event);
  return TRUE;
}

static void
pad_added_cb (GstElement * dbin, GstPad * pad, gpointer user_data)
{
  fail_unless (gst_pad_link (pad, qtest.sinkpad) == GST_PAD_LINK_OK);
}

static void
push_stream_start (const gchar * stream_id)
{
  GstEvent *event;
  GstStream *stream;
  GstCaps *caps = gst_caps_from_string (TEST_CAPS);
  GstSegment segment;
  GstStreamCollection *collection;

  stream = gst_stream_new (stream_id, caps, GST_STREAM_TYPE_VIDEO,
      GST_STREAM_FLAG_NONE);
  event = gst_event_new_stream_start (stream_id);
  gst_event_set_stream (event, stream);
  gst_event_set_group_id (event, gst_util_group_id_next ());

  collection = gst_stream_collection_new (stream_id);
  gst_stream_collection_add_stream (collection, stream);

  fail_unless (gst_pad_push_event (qtest.srcpad, event));
  fail_unless (gst_pad_push_event (qtest.srcpad,
          gst_event_new_stream_collection (collection)));
  gst_object_unref (collection);
  fail_unless (gst_pad_push_event (qtest.srcpad, gst_event_new_caps (caps)));
  gst_caps_unref (caps);

  gst_segment_init (&segment, GST_FORMAT_TIME);
  fail_unless (gst_pad_push_event (qtest.srcpad,
          gst_event_new_segment (&segment)));
}

static GstBuffer *
new_buffer (GstClockTime pts)
{
  GstBuffer *buf = gst_buffer_new_allocate (NULL, 16, NULL);

  GST_BUFFER_PTS (buf) = pts;
  GST_BUFFER_DURATION (buf) = 40 * GST_MSECOND;
  return buf;
}

static gpointer
push_first_buffer (gpointer user_data)
{
  gst_pad_push (qtest.srcpad, new_buffer (0));
  return NULL;
}

static guint
send_qos_and_count (GstClockTime timestamp)
{
  guint n;

  gst_pad_push_event (qtest.sinkpad, gst_event_new_qos (GST_QOS_TYPE_UNDERFLOW,
          1.0, -30 * GST_MSECOND, timestamp));

  g_mutex_lock (&qtest.lock);
  n = qtest.n_qos;
  g_mutex_unlock (&qtest.lock);

  return n;
}

/* In gapless playback, decodebin3 receives the next stream on the same input
 * while buffers of the previous stream are still queued in multiqueue (and
 * downstream). QoS sent upstream for those buffers must not reach the
 * elements producing the new stream, it refers to a different running
 * time. */
GST_START_TEST (test_qos_stream_switch)
{
  GstElement *dbin;
  GstPad *dbin_sink;
  GstCaps *caps;
  GThread *thread;

  memset (&qtest, 0, sizeof (qtest));
  g_mutex_init (&qtest.lock);
  g_cond_init (&qtest.cond);

  dbin = gst_element_factory_make ("decodebin3", NULL);
  fail_unless (dbin != NULL);
  /* No decoder: our caps are the output caps */
  caps = gst_caps_from_string (TEST_CAPS);
  g_object_set (dbin, "caps", caps, NULL);
  gst_caps_unref (caps);
  g_signal_connect (dbin, "pad-added", G_CALLBACK (pad_added_cb), NULL);

  qtest.srcpad = gst_pad_new_from_static_template (&srctemplate, "src");
  gst_pad_set_event_function (qtest.srcpad, src_event);
  qtest.sinkpad = gst_pad_new_from_static_template (&sinktemplate, "sink");
  gst_pad_set_chain_function (qtest.sinkpad, sink_chain);
  gst_pad_set_event_function (qtest.sinkpad, sink_event);
  gst_pad_set_active (qtest.sinkpad, TRUE);

  dbin_sink = gst_element_get_static_pad (dbin, "sink");
  fail_unless (gst_pad_link (qtest.srcpad, dbin_sink) == GST_PAD_LINK_OK);
  gst_object_unref (dbin_sink);
  gst_pad_set_active (qtest.srcpad, TRUE);

  fail_unless (gst_element_set_state (dbin, GST_STATE_PLAYING) !=
      GST_STATE_CHANGE_FAILURE);

  /* First stream, output gets blocked in the chain function on its first
   * buffer */
  push_stream_start ("stream1");
  thread = g_thread_new ("push", push_first_buffer, NULL);

  g_mutex_lock (&qtest.lock);
  while (!qtest.blocked)
    g_cond_wait (&qtest.cond, &qtest.lock);
  fail_unless_equals_int (qtest.n_stream_start, 1);
  g_mutex_unlock (&qtest.lock);
  g_thread_join (thread);

  /* QoS for the first stream reaches upstream */
  fail_unless_equals_int (send_qos_and_count (100 * GST_MSECOND), 1);

  /* Second stream starts on the same input (gapless), it is queued in
   * multiqueue behind the blocked buffer of the first stream */
  fail_unless (gst_pad_push (qtest.srcpad,
          new_buffer (40 * GST_MSECOND)) == GST_FLOW_OK);
  fail_unless (gst_pad_push_event (qtest.srcpad, gst_event_new_eos ()));
  push_stream_start ("stream2");
  fail_unless (gst_pad_push (qtest.srcpad, new_buffer (0)) == GST_FLOW_OK);

  /* QoS for buffers of the first stream must not reach the second one */
  fail_unless_equals_int (send_qos_and_count (40 * GST_MSECOND), 1);

  /* Let the output drain until the second stream comes out */
  g_mutex_lock (&qtest.lock);
  qtest.release = TRUE;
  g_cond_broadcast (&qtest.cond);
  while (qtest.n_stream_start < 2)
    g_cond_wait (&qtest.cond, &qtest.lock);
  g_mutex_unlock (&qtest.lock);

  /* QoS for the second stream reaches upstream again */
  fail_unless_equals_int (send_qos_and_count (100 * GST_MSECOND), 2);

  gst_element_set_state (dbin, GST_STATE_NULL);
  gst_object_unref (dbin);
  gst_object_unref (qtest.srcpad);
  gst_object_unref (qtest.sinkpad);
  g_free (qtest.stream_id);
  g_mutex_clear (&qtest.lock);
  g_cond_clear (&qtest.cond);
}

GST_END_TEST;

static Suite *
decodebin3_suite (void)
{
  Suite *s = suite_create ("decodebin3");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_qos_stream_switch);

  return s;
}

GST_CHECK_MAIN (decodebin3);

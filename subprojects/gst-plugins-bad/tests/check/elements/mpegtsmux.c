/* GStreamer
 *
 * Copyright (C) 2011 Alessandro Decina <alessandro.d@gmail.com>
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

#include <gst/check/gstcheck.h>
#include <gst/check/gstharness.h>
#include <string.h>
#include <gst/video/video.h>

static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE ("sink_%d",
    GST_PAD_SINK,
    GST_PAD_REQUEST,
    GST_STATIC_CAPS_ANY);

static GstStaticPadTemplate video_src_template = GST_STATIC_PAD_TEMPLATE ("src",
    GST_PAD_SRC,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("video/x-h264")
    );

static GstStaticPadTemplate audio_src_template = GST_STATIC_PAD_TEMPLATE ("src",
    GST_PAD_SRC,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("audio/mpeg")
    );

/* For ease of programming we use globals to keep refs for our floating
 * src and sink pads we create; otherwise we always have to do get_pad,
 * get_peer, and then remove references in every test function */
static GstPad *mysrcpad, *mysinkpad;

#define AUDIO_CAPS_STRING "audio/mpeg, " \
                        "channels = (int) 1, " \
                        "rate = (int) 8000, " \
                        "mpegversion = (int) 1, "\
                        "parsed = (boolean) true "
#define VIDEO_CAPS_STRING "video/x-h264, " \
                          "stream-format = (string) byte-stream, " \
                          "alignment = (string) nal, " \
                          "parsed = (boolean) true "

#define KEYFRAME_DISTANCE 10

typedef void (CheckOutputBuffersFunc) (GList * buffers);

/* setup and teardown needs some special handling for muxer */
static GstPad *
setup_src_pad (GstElement * element,
    GstStaticPadTemplate * template, const gchar * sinkname, gchar ** padname)
{
  GstPad *srcpad, *sinkpad;

  GST_DEBUG_OBJECT (element, "setting up sending pad");
  /* sending pad */
  srcpad = gst_pad_new_from_static_template (template, "src");
  fail_if (srcpad == NULL, "Could not create a srcpad");

  if (!(sinkpad = gst_element_get_static_pad (element, sinkname)))
    sinkpad = gst_element_request_pad_simple (element, sinkname);
  fail_if (sinkpad == NULL, "Could not get sink pad from %s",
      GST_ELEMENT_NAME (element));
  /* we can't test the reference count of the sinkpad here because it's either
   * 2 or 3: 1 by us, 1 by tsmux and potentially another one by the srcpad
   * task of tsmux if it just happens to iterate over the pads */
  fail_unless (gst_pad_link (srcpad, sinkpad) == GST_PAD_LINK_OK,
      "Could not link source and %s sink pads", GST_ELEMENT_NAME (element));

  if (padname)
    *padname = g_strdup (GST_PAD_NAME (sinkpad));

  gst_object_unref (sinkpad);   /* because we got it higher up */

  return srcpad;
}

static void
teardown_src_pad (GstElement * element, const gchar * sinkname)
{
  GstPad *srcpad, *sinkpad;

  /* clean up floating src pad */
  if (!(sinkpad = gst_element_get_static_pad (element, sinkname)))
    sinkpad = gst_element_request_pad_simple (element, sinkname);
  srcpad = gst_pad_get_peer (sinkpad);

  gst_pad_unlink (srcpad, sinkpad);
  GST_DEBUG ("src %p", srcpad);

  gst_object_unref (sinkpad);
  gst_object_unref (srcpad);
  gst_object_unref (srcpad);

}

static GstElement *
setup_tsmux (GstStaticPadTemplate * srctemplate, const gchar * sinkname,
    gchar ** padname)
{
  GstElement *mux;

  GST_DEBUG ("setup_tsmux");
  mux = gst_check_setup_element ("mpegtsmux");
  mysrcpad = setup_src_pad (mux, srctemplate, sinkname, padname);
  mysinkpad = gst_check_setup_sink_pad (mux, &sink_template);
  gst_pad_set_active (mysrcpad, TRUE);
  gst_pad_set_active (mysinkpad, TRUE);

  return mux;
}

static void
cleanup_tsmux (GstElement * mux, const gchar * sinkname)
{
  GST_DEBUG ("cleanup_mux");
  gst_element_set_state (mux, GST_STATE_NULL);

  gst_pad_set_active (mysrcpad, FALSE);
  gst_pad_set_active (mysinkpad, FALSE);
  teardown_src_pad (mux, sinkname);
  gst_check_teardown_sink_pad (mux);
  gst_check_teardown_element (mux);
  gst_check_drop_buffers ();
}

static void
check_tsmux_pad_given_muxer (GstElement * mux,
    const gchar * src_caps_string, gint pes_id, gint pmt_id,
    CheckOutputBuffersFunc check_func, guint n_bufs, gssize input_buf_size)
{
  GstClockTime ts;
  GstBuffer *inbuffer, *outbuffer;
  GstCaps *caps;
  gint num_buffers;
  gint i;
  gint pmt_pid = -1, el_pid = -1, pcr_pid = -1, packets = 0;
  GstQuery *drain;

  caps = gst_caps_from_string (src_caps_string);
  gst_check_setup_events (mysrcpad, mux, caps, GST_FORMAT_TIME);
  gst_caps_unref (caps);

  ts = 0;
  for (i = 0; i < n_bufs; ++i) {
    GstFlowReturn flow;

    if (input_buf_size >= 0)
      inbuffer = gst_buffer_new_and_alloc (input_buf_size);
    else
      inbuffer = gst_buffer_new_and_alloc (g_random_int_range (1, 49141));

    GST_BUFFER_TIMESTAMP (inbuffer) = ts;
    ASSERT_BUFFER_REFCOUNT (inbuffer, "inbuffer", 1);

    if (i % KEYFRAME_DISTANCE == 0 && pes_id == 0xe0) {
      GST_TRACE ("input keyframe");
      GST_BUFFER_FLAG_UNSET (inbuffer, GST_BUFFER_FLAG_DELTA_UNIT);
    } else {
      GST_TRACE ("input delta");
      GST_BUFFER_FLAG_SET (inbuffer, GST_BUFFER_FLAG_DELTA_UNIT);
    }
    flow = gst_pad_push (mysrcpad, inbuffer);
    if (flow != GST_FLOW_OK)
      fail ("Got %s flow instead of OK", gst_flow_get_name (flow));
    ts += 40 * GST_MSECOND;
  }

  drain = gst_query_new_drain ();
  gst_pad_peer_query (mysrcpad, drain);
  gst_query_unref (drain);

  if (check_func)
    check_func (buffers);

  num_buffers = g_list_length (buffers);
  /* all output might get aggregated */
  fail_unless (num_buffers >= 1);

  /* collect buffers in adapter for convenience */
  for (i = 0; i < num_buffers; ++i) {
    guint8 *odata;
    gint size;
    GstMapInfo map;

    outbuffer = GST_BUFFER (buffers->data);
    fail_if (outbuffer == NULL);
    buffers = g_list_remove (buffers, outbuffer);
    ASSERT_BUFFER_REFCOUNT (outbuffer, "outbuffer", 1);

    gst_buffer_map (outbuffer, &map, GST_MAP_READ);
    odata = map.data;
    size = map.size;
    fail_unless (size % 188 == 0);

    for (; size; odata += 188, size -= 188) {
      guint pid, y;
      guint8 *data = odata;

      /* need sync_byte */
      fail_unless (*data == 0x47);
      data++;

      y = GST_READ_UINT16_BE (data);
      pid = y & (0x1FFF);
      data += 2;
      GST_TRACE ("pid: %d", pid);

      y = (y >> 14) & 0x1;
      /* only check packets with payload_start_indicator == 1 */
      if (!y) {
        GST_TRACE ("not at start");
        continue;
      }

      y = *data;
      data++;

      if (y & 0x20) {
        /* adaptation field */
        y = *data;
        data++;
        data += y;
        GST_TRACE ("adaptation %d", y);
      }

      if (pid == 0) {
        /* look for PAT */
        /* pointer field */
        y = *data;
        data++;
        data += y;
        /* table_id */
        y = *data;
        data++;
        fail_unless (y == 0x0);
        /* skip */
        data += 5;
        /* section_number */
        y = *data;
        fail_unless (y == 0);
        data++;
        /* last_section_number */
        y = *data;
        fail_unless (y == 0);
        data++;
        /* program_number */
        y = GST_READ_UINT16_BE (data);
        fail_unless (y != 0);
        data += 2;
        /* program_map_PID */
        y = GST_READ_UINT16_BE (data);
        pmt_pid = y & 0x1FFF;
        fail_unless (pmt_pid > 0x10 && pmt_pid != 0x1FF);
      } else if (pid == pmt_pid) {
        /* look for PMT */
        /* pointer field */
        y = *data;
        data++;
        data += y;
        /* table_id */
        y = *data;
        data++;
        fail_unless (y == 0x2);
        /* skip */
        data += 5;
        /* section_number */
        y = *data;
        fail_unless (y == 0);
        data++;
        /* last_section_number */
        y = *data;
        fail_unless (y == 0);
        data++;
        /* PCR_PID */
        y = GST_READ_UINT16_BE (data);
        data += 2;
        pcr_pid = y & 0x1FFF;
        /* program_info_length */
        y = GST_READ_UINT16_BE (data);
        data += 2;
        y = y & 0x0FFF;
        data += y;
        /* parsing only ES stream */
        /* stream_type */
        y = *data;
        data++;
        fail_unless (y == pmt_id);
        /* elementary_PID */
        y = GST_READ_UINT16_BE (data);
        data += 2;
        el_pid = y & 0x1FFF;
        fail_unless (el_pid > 0x10 && el_pid != 0x1FF);
      } else if (pid == el_pid) {
        packets++;
        /* expect to see a PES packet start */
        y = GST_READ_UINT32_BE (data);
        fail_unless (y >> 8 == 0x1);
        /* stream_id */
        y = y & 0xFF;
        fail_unless ((pes_id & 0xF0) == (y & 0xF0));
      }
    }
    gst_buffer_unmap (outbuffer, &map);
    gst_buffer_unref (outbuffer);
    outbuffer = NULL;
  }

  fail_unless (pmt_pid > 0);
  fail_unless (el_pid > 0);
  fail_unless (pcr_pid == el_pid);
  fail_unless (packets > 0);

  g_list_free (buffers);
  buffers = NULL;
}

static void
check_tsmux_pad (GstStaticPadTemplate * srctemplate,
    const gchar * src_caps_string, gint pes_id, gint pmt_id,
    const gchar * sinkname, CheckOutputBuffersFunc check_func, guint n_bufs,
    gssize input_buf_size, guint alignment)
{
  gchar *padname;
  GstElement *mux;

  mux = setup_tsmux (srctemplate, sinkname, &padname);

  if (alignment != 0)
    g_object_set (mux, "alignment", alignment, NULL);

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  check_tsmux_pad_given_muxer (mux, src_caps_string, pes_id, pmt_id,
      check_func, n_bufs, input_buf_size);

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_START_TEST (test_reappearing_pad_while_playing)
{
  gchar *padname;
  GstElement *mux;
  GstPad *pad;

  mux = gst_check_setup_element ("mpegtsmux");
  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  mysinkpad = gst_check_setup_sink_pad (mux, &sink_template);
  gst_pad_set_active (mysrcpad, TRUE);
  gst_pad_set_active (mysinkpad, TRUE);

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  check_tsmux_pad_given_muxer (mux, VIDEO_CAPS_STRING, 0xE0, 0x1b, NULL, 1, 1);

  pad = gst_element_get_static_pad (mux, padname);
  gst_pad_set_active (mysrcpad, FALSE);
  teardown_src_pad (mux, padname);
  gst_element_release_request_pad (mux, pad);
  gst_object_unref (pad);
  g_free (padname);

  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  gst_pad_set_active (mysrcpad, TRUE);

  check_tsmux_pad_given_muxer (mux, VIDEO_CAPS_STRING, 0xE0, 0x1b, NULL, 1, 1);

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

GST_START_TEST (test_reappearing_pad_while_stopped)
{
  gchar *padname;
  GstElement *mux;
  GstPad *pad;

  mux = gst_check_setup_element ("mpegtsmux");
  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  mysinkpad = gst_check_setup_sink_pad (mux, &sink_template);
  gst_pad_set_active (mysrcpad, TRUE);
  gst_pad_set_active (mysinkpad, TRUE);

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  check_tsmux_pad_given_muxer (mux, VIDEO_CAPS_STRING, 0xE0, 0x1b, NULL, 1, 1);

  gst_element_set_state (mux, GST_STATE_NULL);

  pad = gst_element_get_static_pad (mux, padname);
  gst_pad_set_active (mysrcpad, FALSE);
  teardown_src_pad (mux, padname);
  gst_element_release_request_pad (mux, pad);
  gst_object_unref (pad);
  g_free (padname);

  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  gst_pad_set_active (mysrcpad, TRUE);

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  check_tsmux_pad_given_muxer (mux, VIDEO_CAPS_STRING, 0xE0, 0x1b, NULL, 1, 1);

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

GST_START_TEST (test_unused_pad)
{
  gchar *padname;
  GstElement *mux;
  GstPad *pad;

  mux = gst_check_setup_element ("mpegtsmux");
  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  mysinkpad = gst_check_setup_sink_pad (mux, &sink_template);
  gst_pad_set_active (mysrcpad, TRUE);
  gst_pad_set_active (mysinkpad, TRUE);

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  pad = gst_element_get_static_pad (mux, padname);
  gst_pad_set_active (mysrcpad, FALSE);
  teardown_src_pad (mux, padname);
  gst_element_release_request_pad (mux, pad);
  gst_object_unref (pad);
  g_free (padname);

  mysrcpad = setup_src_pad (mux, &video_src_template, "sink_%d", &padname);
  gst_pad_set_active (mysrcpad, TRUE);

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

GST_START_TEST (test_video)
{
  check_tsmux_pad (&video_src_template, VIDEO_CAPS_STRING, 0xE0, 0x1b,
      "sink_%d", NULL, 1, 1, 0);
}

GST_END_TEST;


GST_START_TEST (test_audio)
{
  check_tsmux_pad (&audio_src_template, AUDIO_CAPS_STRING, 0xC0, 0x03,
      "sink_%d", NULL, 1, 1, 0);
}

GST_END_TEST;

GST_START_TEST (test_multiple_state_change)
{
  GstElement *mux;
  gchar *padname;
  GstSegment segment;
  GstCaps *caps;
  size_t i;

  /* it's just a sample of all possible permutations of all states and their
   * transitions */
  GstState states[] = { GST_STATE_PLAYING, GST_STATE_PAUSED, GST_STATE_PLAYING,
    GST_STATE_READY, GST_STATE_PAUSED, GST_STATE_PLAYING, GST_STATE_NULL
  };

  size_t num_transitions_to_test = 10;

  mux = setup_tsmux (&video_src_template, "sink_%d", &padname);
  gst_segment_init (&segment, GST_FORMAT_TIME);

  caps = gst_caps_from_string (VIDEO_CAPS_STRING);
  gst_check_setup_events (mysrcpad, mux, caps, GST_FORMAT_TIME);
  gst_caps_unref (caps);

  for (i = 0; i < num_transitions_to_test; ++i) {
    GstQuery *drain;
    GstState next_state = states[i % G_N_ELEMENTS (states)];
    fail_unless (gst_element_set_state (mux,
            next_state) == GST_STATE_CHANGE_SUCCESS,
        "could not set to %s", gst_state_get_name (next_state));

    /* push some buffers when playing - this triggers a lot of activity */
    if (GST_STATE_PLAYING == next_state) {
      GstBuffer *inbuffer;

      fail_unless (gst_pad_push_event (mysrcpad,
              gst_event_new_segment (&segment)));

      inbuffer = gst_buffer_new_and_alloc (1);
      ASSERT_BUFFER_REFCOUNT (inbuffer, "inbuffer", 1);

      GST_BUFFER_PTS (inbuffer) = 0;
      fail_unless (GST_FLOW_OK == gst_pad_push (mysrcpad, inbuffer));

      drain = gst_query_new_drain ();
      gst_pad_peer_query (mysrcpad, drain);
      gst_query_unref (drain);
    }
  }

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

static void
test_align_check_output (GList * bufs)
{
  GST_LOG ("%u buffers", g_list_length (bufs));
  while (bufs != NULL) {
    GstBuffer *buf = bufs->data;
    gsize size;

    size = gst_buffer_get_size (buf);
    GST_LOG ("buffer, size = %5u", (guint) size);
    fail_unless_equals_int (size, 7 * 188);
    bufs = bufs->next;
  }
}

GST_START_TEST (test_align)
{
  check_tsmux_pad (&video_src_template, VIDEO_CAPS_STRING, 0xE0, 0x1b,
      "sink_%d", test_align_check_output, 817, -1, 7);
}

GST_END_TEST;

static void
test_keyframe_propagation_check_output (GList * bufs)
{
  guint keyframe_count = 0;

  GST_LOG ("%u buffers", g_list_length (bufs));
  while (bufs != NULL) {
    GstBuffer *buf = bufs->data;
    gboolean keyunit;

    keyunit = !GST_BUFFER_FLAG_IS_SET (buf, GST_BUFFER_FLAG_DELTA_UNIT);

    if (keyunit)
      ++keyframe_count;

    GST_LOG ("buffer, keyframe=%d", keyunit);
    bufs = bufs->next;
  }
  fail_unless_equals_int (keyframe_count, 50 / KEYFRAME_DISTANCE);
}

GST_START_TEST (test_keyframe_flag_propagation)
{
  check_tsmux_pad (&video_src_template, VIDEO_CAPS_STRING, 0xE0, 0x1b,
      "sink_%d", test_keyframe_propagation_check_output, 50, -1, 0);
}

GST_END_TEST;

static GstBusSyncReply
caps_noop_change_bus_cb (GstBus * bus, GstMessage * message, gpointer user_data)
{
  if (GST_MESSAGE_TYPE (message) == GST_MESSAGE_ERROR) {
    GST_ERROR ("Got bus message %" GST_PTR_FORMAT, message);
    fail_unless (GST_MESSAGE_TYPE (message) != GST_MESSAGE_ERROR);
  }
  return GST_BUS_PASS;
}

GST_START_TEST (test_caps_noop_change)
{
  GstElement *pipeline =
      gst_parse_launch
      ("audiotestsrc ! opusenc ! .sink_65 mpegtsmux name=mux ! fakesink",
      NULL);
  fail_unless (pipeline != NULL, "Could not create pipeline");

  /* Check that we do not receive any ERROR message */
  GstBus *bus = gst_element_get_bus (pipeline);
  gst_bus_set_sync_handler (bus, caps_noop_change_bus_cb, NULL, NULL);
  gst_object_unref (bus);

  /* Wait for the pipeline to be playing */
  gst_element_set_state (pipeline, GST_STATE_PLAYING);
  fail_unless (gst_element_get_state (pipeline, NULL, NULL,
          GST_CLOCK_TIME_NONE) == GST_STATE_CHANGE_SUCCESS);

  /* Resend the same caps, this used to post an ERROR message on the bus:
   * error: Stream type change from 06 to 8f not supported */
  GstElement *mux = gst_bin_get_by_name (GST_BIN (pipeline), "mux");
  fail_unless (mux != NULL);

  GstPad *sinkpad = gst_element_get_static_pad (mux, "sink_65");
  fail_unless (sinkpad != NULL);

  GstEvent *caps_event = gst_pad_get_sticky_event (sinkpad, GST_EVENT_CAPS, 0);
  gst_pad_send_event (sinkpad, caps_event);

  /* Wait for the caps event to be processed */
  GstQuery *drain = gst_query_new_drain ();
  gst_pad_query (sinkpad, drain);
  gst_query_unref (drain);

  gst_object_unref (sinkpad);
  gst_object_unref (mux);

  gst_element_set_state (pipeline, GST_STATE_NULL);
  gst_object_unref (pipeline);
}

GST_END_TEST;

/* A sink for tests that generate a lot of output: it only counts the bytes */
G_LOCK_DEFINE_STATIC (out_lock);
static guint64 out_bytes;

static GstFlowReturn
counting_chain_func (GstPad * pad, GstObject * parent, GstBuffer * buffer)
{
  G_LOCK (out_lock);
  out_bytes += gst_buffer_get_size (buffer);
  G_UNLOCK (out_lock);

  gst_buffer_unref (buffer);
  return GST_FLOW_OK;
}

static guint64
get_out_bytes (void)
{
  guint64 ret;

  G_LOCK (out_lock);
  ret = out_bytes;
  G_UNLOCK (out_lock);

  return ret;
}

/* A very low constant bitrate (about three TS packets per second) keeps the
 * amount of output small even for a stream spanning many hours. It is
 * deliberately not a multiple of the TS packet size, so that the padding
 * decision has to round. The PSI and PCR are made rare so the muxer has room
 * to pad. */
#define LOW_BITRATE G_GUINT64_CONSTANT (4511)

static GstElement *
setup_counting_tsmux (gchar ** padname)
{
  GstElement *mux;
  GstPad *srcpad;

  mux = gst_check_setup_element ("mpegtsmux");

  /* Set before the pad is requested: the PMT interval is applied to the
   * program when its pad gets one */
  g_object_set (mux, "bitrate", LOW_BITRATE, "pat-interval", 450000,
      "pmt-interval", 450000, "si-interval", 450000, "pcr-interval", 450000,
      NULL);

  mysrcpad = setup_src_pad (mux, &audio_src_template, "sink_%d", padname);
  mysinkpad = gst_pad_new_from_static_template (&sink_template, "sink");
  gst_pad_set_chain_function (mysinkpad, counting_chain_func);

  srcpad = gst_element_get_static_pad (mux, "src");
  fail_unless (gst_pad_link (srcpad, mysinkpad) == GST_PAD_LINK_OK);
  gst_object_unref (srcpad);

  gst_pad_set_active (mysrcpad, TRUE);
  gst_pad_set_active (mysinkpad, TRUE);

  G_LOCK (out_lock);
  out_bytes = 0;
  G_UNLOCK (out_lock);

  return mux;
}

static void
cleanup_counting_tsmux (GstElement * mux, const gchar * padname)
{
  GstPad *srcpad;

  gst_element_set_state (mux, GST_STATE_NULL);

  gst_pad_set_active (mysrcpad, FALSE);
  gst_pad_set_active (mysinkpad, FALSE);
  teardown_src_pad (mux, padname);

  srcpad = gst_element_get_static_pad (mux, "src");
  gst_pad_unlink (srcpad, mysinkpad);
  gst_object_unref (srcpad);
  gst_object_unref (mysinkpad);

  gst_check_teardown_element (mux);
}

static GstElement *
setup_low_bitrate_tsmux (gchar ** padname)
{
  GstElement *mux = setup_counting_tsmux (padname);
  GstCaps *caps;

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  caps = gst_caps_from_string (AUDIO_CAPS_STRING);
  gst_check_setup_events (mysrcpad, mux, caps, GST_FORMAT_TIME);
  gst_caps_unref (caps);

  return mux;
}

static GstFlowReturn
push_small_buffer_pts_only (GstClockTime ts)
{
  GstBuffer *buffer = gst_buffer_new_and_alloc (400);

  gst_buffer_memset (buffer, 0, 0, 400);
  GST_BUFFER_PTS (buffer) = ts;
  GST_BUFFER_DTS (buffer) = GST_CLOCK_TIME_NONE;
  GST_BUFFER_DURATION (buffer) = 2 * GST_SECOND;

  return gst_pad_push (mysrcpad, buffer);
}

static GstFlowReturn
push_small_buffer (GstClockTime ts)
{
  /* Large enough for three TS packets: the muxer pads before each one, and
   * all of them see the same timestamp, like the packets of a video frame */
  GstBuffer *buffer = gst_buffer_new_and_alloc (400);

  gst_buffer_memset (buffer, 0, 0, 400);
  GST_BUFFER_PTS (buffer) = ts;
  GST_BUFFER_DTS (buffer) = ts;
  GST_BUFFER_DURATION (buffer) = 2 * GST_SECOND;

  return gst_pad_push (mysrcpad, buffer);
}

static void
drain_tsmux (void)
{
  GstQuery *drain = gst_query_new_drain ();

  gst_pad_peer_query (mysrcpad, drain);
  gst_query_unref (drain);
}

/* A TS packet: 4 byte header, then payload of 184 bytes when the
 * adaptation field is absent or shorter */
#define TS_PACKET_SIZE 188

/* Inspect one 188-byte TS packet emitted for our program:
 *
 * - an adaptation field carrying no flags (pure stuffing) must be exactly as
 *   large as the amount of stuffing it provides, never larger. The historical
 *   implementation wrote at least 2 bytes (length + zeroed flags byte), which
 *   is correct when 2 or more stuffing bytes are needed but wastes a whole
 *   packet when only 1 byte is needed;
 * - an adaptation field of length 0 has no flags byte and can only exist to
 *   stuff a single byte, so the packet must carry 183 payload bytes; verify
 *   that it holds the complete PES: start code, PTS-only header, and then our
 *   input data all the way to the end of the packet. */
static void
check_stuffing_packet (const guint8 * pkt, gint input_size, guint8 fill,
    gint * our_pid, gboolean * saw_corner)
{
  const guint16 pid = (guint16) (((pkt[1] & 0x1f) << 8) | pkt[2]);
  const guint8 has_adapt = pkt[3] & 0x20;
  guint payload_offs = 4;

  if (has_adapt)
    payload_offs += pkt[4] + 1;

  /* Identify the program stream by its audio PES start code */
  if (*our_pid == -1 && (pkt[1] & 0x40) && payload_offs + 4 <= TS_PACKET_SIZE &&
      memcmp (&pkt[payload_offs], "\x00\x00\x01\xc0", 4) == 0)
    *our_pid = pid;

  if (pid != *our_pid || !has_adapt)
    return;

  {
    const guint payload_len = TS_PACKET_SIZE - payload_offs;

    if (pkt[4] == 0) {
      /* Single-byte adaptation field: no flags byte, pure stuffing of exactly
       * one byte, and the payload must fill the rest of the packet */
      const guint8 *p;
      guint16 pes_len;
      guint k;

      fail_unless ((pkt[3] & 0x30) == 0x30 && (pkt[1] & 0x40) &&
          payload_len == 183,
          "length-0 adaptation field in a packet with %u payload bytes",
          payload_len);

      p = &pkt[payload_offs];
      fail_unless (memcmp (p, "\x00\x00\x01\xc0", 4) == 0,
          "missing audio PES start code in stuffing packet");
      /* Not data aligned, PTS only */
      fail_unless (p[6] == 0x81 && p[7] == 0x80,
          "unexpected PES flags %02x %02x", p[6], p[7]);
      pes_len = (guint16) ((p[4] << 8) | p[5]);
      fail_unless (pes_len == 3 + p[8] + input_size,
          "PES length %u does not cover header (%u bytes) and payload (%d)",
          pes_len, 3 + p[8], input_size);
      /* Header + payload must reach exactly the end of the packet, so that
       * no byte of this input was written to a second packet */
      fail_unless (payload_offs + 9 + p[8] + input_size == TS_PACKET_SIZE,
          "PES does not fill the packet: %u + %u + %u != %d",
          payload_offs, 9 + p[8], input_size, TS_PACKET_SIZE);
      for (k = 0; k < input_size; k++) {
        if (p[9 + p[8] + k] != fill) {
          fail_unless (FALSE,
              "payload byte %u is 0x%02x, expected 0x%02x (header: %02x "
              "%02x %02x %02x | %02x %02x %02x %02x %02x)", k,
              p[9 + p[8] + k], fill, p[4], p[5], p[6], p[7], p[8], p[9],
              p[10], p[11], p[12]);
        }
      }

      *saw_corner = TRUE;
    } else if (pkt[5] == 0x00) {
      /* Pure stuffing: the field must be exactly as large as needed */
      fail_unless (pkt[4] + 1 == 184 - payload_len,
          "adaptation field of %u bytes where %u stuffing byte(s) were "
          "needed (%u payload bytes)", pkt[4] + 1, 184 - payload_len,
          payload_len);
    }
  }
}

/* A PES left with exactly one byte less than a full TS payload (183 bytes)
 * needs a single byte of adaptation stuffing, which must be written as a
 * length-0 adaptation field. The old implementation always wrote at least 2
 * bytes (length + zeroed flags), so the last byte of the PES spilled into a
 * second, almost entirely stuffed, TS packet.
 *
 * Sweep the input size so that one of the emitted PES is exactly 183 bytes;
 * each push+drain produces one PES, and the output is checked as it arrives. */
GST_START_TEST (test_single_byte_stuffing)
{
  GstHarness *h;
  GstCaps *caps;
  GstBuffer *buf;
  GstEvent *event;
  GstQuery *drain;
  gint our_pid = -1;
  gboolean saw_corner = FALSE;
  guint i;

  h = gst_harness_new_with_padnames ("mpegtsmux", "sink_%d", "src");
  /* Rare PCR, so that only the first packet has an adaptation field with a
   * PCR in it. 10 seconds on the 90kHz clock */
  g_object_set (h->element, "pcr-interval", 10 * 90000, NULL);

  caps = gst_caps_from_string (AUDIO_CAPS_STRING);
  gst_harness_set_src_caps (h, caps);

  for (i = 150; i <= 200; i++) {
    guint n_prog = 0;

    buf = gst_buffer_new_and_alloc (i);
    gst_buffer_memset (buf, 0, (guint8) (i % 250 + 1), i);
    GST_BUFFER_PTS (buf) = i * 40 * GST_MSECOND;
    GST_BUFFER_DTS (buf) = GST_CLOCK_TIME_NONE;
    /* Not a random access point, so the muxer does not force an adaptation
     * field on it */
    GST_BUFFER_FLAG_SET (buf, GST_BUFFER_FLAG_DELTA_UNIT);

    fail_unless (gst_harness_push (h, buf) == GST_FLOW_OK,
        "pushing a buffer of size %u failed", i);

    /* Small audio buffers are accumulated inside the muxer until they reach
     * the configured target size; the drain query flushes the accumulated
     * PES so that each iteration produces exactly one PES unit */
    drain = gst_query_new_drain ();
    gst_pad_peer_query (h->srcpad, drain);
    gst_query_unref (drain);

    /* Discard the events emitted on the output side */
    while ((event = gst_harness_try_pull_event (h)) != NULL)
      gst_event_unref (event);

    while ((buf = gst_harness_try_pull (h)) != NULL) {
      GstMapInfo map;
      gsize off;

      fail_unless (gst_buffer_get_size (buf) % TS_PACKET_SIZE == 0,
          "output buffer of size %" G_GSIZE_FORMAT " is not a multiple of"
          " the TS packet size");
      gst_buffer_map (buf, &map, GST_MAP_READ);
      for (off = 0; off + TS_PACKET_SIZE <= map.size; off += TS_PACKET_SIZE) {
        const guint8 *p = map.data + off;
        const guint16 pid2 = (guint16) (((p[1] & 0x1f) << 8) | p[2]);

        check_stuffing_packet (p, i, (guint8) (i % 250 + 1), &our_pid,
            &saw_corner);
        if (pid2 == our_pid)
          n_prog++;
      }
      gst_buffer_unmap (buf, &map);
      gst_buffer_unref (buf);
    }

    /* An audio PES unit that fits in one TS payload must not be split into
     * two packets: if it takes S <= 184 bytes, the adaptation field of the
     * (single) PUSI packet can carry up to 184 - S stuffing bytes and no
     * second packet is needed. Two packets mean the muxer wrote a minimal
     * two-byte adaptation field even though one stuffing byte would do, i.e.
     * it wasted a whole TS packet on one byte of data. */
    if (14 + i <= 184)
      fail_unless (n_prog == 1,
          "PES unit of %d bytes emitted %u packets on the program PID; "
          "only one is needed", 14 + i, n_prog);
  }

  /* The sweep must have hit the corner case, or this test checked nothing */
  fail_unless (our_pid != -1 && saw_corner,
      "no packet with a single byte of adaptation stuffing was emitted");

  gst_harness_teardown (h);
}

GST_END_TEST;

/* With a constant bitrate, the muxer pads the output with stuffing packets
 * so that the bytes written follow the timestamps. The padding decision used
 * to compare the running bitrate truncated to whole bits per second, which
 * let the muxer run up to 1 bit/s too fast, so the PCR (derived from the byte
 * count) gained on the PTS/DTS by 1/bitrate seconds for every second of
 * stream.
 *
 * Feed one small buffer every two seconds of stream time for twelve hours; the
 * timestamps are made up, so the test does not take that long. The bytes
 * written must stay within a few packets of bitrate * duration. The old
 * comparison overshoots by duration * 1 bit/s, i.e. about 29 packets more. */
GST_START_TEST (test_constant_bitrate_does_not_drift)
{
  const guint n_seconds = 12 * 3600;
  gchar *padname;
  GstElement *mux;
  gint64 expected, excess;
  guint i;

  mux = setup_low_bitrate_tsmux (&padname);

  for (i = 0; i <= n_seconds; i += 2) {
    GstFlowReturn flow = push_small_buffer (i * GST_SECOND);
    fail_unless (flow == GST_FLOW_OK, "Got %s flow instead of OK at %us",
        gst_flow_get_name (flow), i);
  }
  drain_tsmux ();

  expected = (gint64) (LOW_BITRATE * n_seconds / 8);
  excess = (gint64) get_out_bytes () - expected;
  GST_INFO ("wrote %" G_GUINT64_FORMAT " bytes, expected about %"
      G_GINT64_FORMAT ", excess %" G_GINT64_FORMAT " bytes (%.1f packets)",
      get_out_bytes (), expected, excess, excess / 188.0);

  /* The packets before the first padding decision and the last PES are not
   * accounted for, which is a handful of packets at most */
  fail_unless (excess > -16 * 188 && excess < 16 * 188,
      "Wrote %" G_GUINT64_FORMAT " bytes for a stream that should take about "
      "%" G_GINT64_FORMAT " (%.1f packets too many)", get_out_bytes (),
      expected, excess / 188.0);

  cleanup_counting_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

/* The padding decision is based on the time elapsed since the first
 * timestamp of the PCR stream, which is its DTS or, if it has none, its PTS.
 * A backwards DTS is clipped by the muxer, but a PTS going backwards (for a
 * stream with PTS only, e.g. reordered) is not, so the elapsed time can be
 * negative. The muxer must not treat that as a huge elapsed time, which makes
 * it write stuffing packets forever. */
GST_START_TEST (test_no_endless_padding_before_first_pts)
{
  gchar *padname;
  GstElement *mux;

  mux = setup_low_bitrate_tsmux (&padname);

  /* Drain after each buffer, so the muxer does not accumulate them into a
   * single PES packet */
  fail_unless (push_small_buffer_pts_only (1000 * GST_SECOND) == GST_FLOW_OK);
  drain_tsmux ();
  fail_unless (push_small_buffer_pts_only (500 * GST_SECOND) == GST_FLOW_OK);
  drain_tsmux ();
  fail_unless (push_small_buffer_pts_only (1001 * GST_SECOND) == GST_FLOW_OK);
  drain_tsmux ();

  fail_unless (get_out_bytes () < 64 * 1024,
      "Wrote %" G_GUINT64_FORMAT " bytes for three small buffers",
      get_out_bytes ());

  cleanup_counting_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

GST_START_TEST (test_bitrate_late_start_pts)
{
  /* Scenario:
   * - A muxer is added to a running pipeline and has to start from a non-zero PTS.
   * - Bitrate is set to non-zero value.
   * tsmux calculates data packets PTS from its byte count, and basetsmux
   * derives output_ts_offset from such a packet.
   * When a PCR-only packets arrives, it has no PTS. So basetsmux used to take
   * the input time and add output_ts_offset once again, leading to PTS doubling
   * just for one buffer, and a synchronized sink blocking.
   * The fix is to let it follow segment current position.
   * The test makes sure PTS does not jump */
  gchar *padname;
  GstElement *mux;
  GstCaps *caps;
  GstSegment segment;
  GstClockTime ts, start = 100 * GST_SECOND, end;
  GstQuery *drain;
  guint i;
  GList *l;

  mux = setup_tsmux (&video_src_template, "sink_%d", &padname);
  /* 1 Mbit/s, so there is plenty of padding and PCR-only packets */
  g_object_set (mux, "bitrate", (guint64) 1000000, NULL);
  /* start the output at the running time of the first buffer, not at 0 */
  gst_util_set_object_arg (G_OBJECT (mux), "start-time-selection", "first");

  fail_unless (gst_element_set_state (mux,
          GST_STATE_PLAYING) == GST_STATE_CHANGE_SUCCESS,
      "could not set to playing");

  fail_unless (gst_pad_push_event (mysrcpad,
          gst_event_new_stream_start ("test")));
  caps = gst_caps_from_string (VIDEO_CAPS_STRING);
  fail_unless (gst_pad_set_caps (mysrcpad, caps));
  gst_caps_unref (caps);
  gst_segment_init (&segment, GST_FORMAT_TIME);
  /* the muxer sees running time: it starts late, at 100s, not at 0 */
  segment.base = start;
  fail_unless (gst_pad_push_event (mysrcpad, gst_event_new_segment (&segment)));

  ts = 0;
  for (i = 0; i < 50; ++i) {
    GstBuffer *inbuffer = gst_buffer_new_and_alloc (400);
    GstFlowReturn flow;

    GST_BUFFER_PTS (inbuffer) = GST_BUFFER_DTS (inbuffer) = ts;
    if (i % KEYFRAME_DISTANCE == 0)
      GST_BUFFER_FLAG_UNSET (inbuffer, GST_BUFFER_FLAG_DELTA_UNIT);
    else
      GST_BUFFER_FLAG_SET (inbuffer, GST_BUFFER_FLAG_DELTA_UNIT);

    flow = gst_pad_push (mysrcpad, inbuffer);
    fail_unless_equals_int (flow, GST_FLOW_OK);
    ts += 40 * GST_MSECOND;
  }
  end = start + ts;

  drain = gst_query_new_drain ();
  gst_pad_peer_query (mysrcpad, drain);
  gst_query_unref (drain);

  fail_unless (buffers != NULL);
  for (l = buffers; l; l = l->next) {
    GstBuffer *out = GST_BUFFER (l->data);

    GST_LOG ("output PTS %" GST_TIME_FORMAT,
        GST_TIME_ARGS (GST_BUFFER_PTS (out)));
    fail_unless (GST_BUFFER_PTS_IS_VALID (out));
    /* allow one second of slack for the muxer's own latency/PCR offset */
    fail_unless (GST_BUFFER_PTS (out) + GST_SECOND >= start
        && GST_BUFFER_PTS (out) <= end + GST_SECOND,
        "output PTS %" GST_TIME_FORMAT " outside of the input range %"
        GST_TIME_FORMAT " - %" GST_TIME_FORMAT,
        GST_TIME_ARGS (GST_BUFFER_PTS (out)), GST_TIME_ARGS (start),
        GST_TIME_ARGS (end));
  }

  cleanup_tsmux (mux, padname);
  g_free (padname);
}

GST_END_TEST;

static Suite *
mpegtsmux_suite (void)
{
  Suite *s = suite_create ("mpegtsmux");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);

  tcase_add_test (tc_chain, test_audio);
  tcase_add_test (tc_chain, test_video);
  tcase_add_test (tc_chain, test_multiple_state_change);
  tcase_add_test (tc_chain, test_align);
  tcase_add_test (tc_chain, test_keyframe_flag_propagation);
  tcase_add_test (tc_chain, test_reappearing_pad_while_playing);
  tcase_add_test (tc_chain, test_reappearing_pad_while_stopped);
  tcase_add_test (tc_chain, test_unused_pad);
  tcase_add_test (tc_chain, test_caps_noop_change);
  tcase_add_test (tc_chain, test_constant_bitrate_does_not_drift);
  tcase_add_test (tc_chain, test_no_endless_padding_before_first_pts);
  tcase_add_test (tc_chain, test_bitrate_late_start_pts);
  tcase_add_test (tc_chain, test_single_byte_stuffing);

  return s;
}

GST_CHECK_MAIN (mpegtsmux);

/* GStreamer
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
#include "config.h"
#endif

#include <gst/check/gstcheck.h>
#include <glib/gstdio.h>        /* g_unlink */

/* Scenarios driving ParseBin through situations its autoplug, end-pad
 * sorting and caps-commitment code treats specially. Everything is fed by
 * fake elements plus registered typefind functions, so no plugin beyond
 * core and playback is required.
 *
 * Data-driven, not state-driven: the fake parser and demuxer fan out pads
 * and events from their chain function, so parsebin's blocking probes
 * unblock exactly the way a real stream unblocks them. */

/***** typefind functions *****/

#define TESTPARSER_MAGIC "TESTPARSER"
#define TESTDEMUX_MAGIC  "TESTDEMUX0"
#define MAGIC_LEN 10
#define MAGIC_FILE_SIZE 64

/* High enough to outrank anything else the test environment registers,
 * whether typefind functions or element factories. */
#define TEST_RANK (GST_RANK_PRIMARY + 1000)

static void
suggest_one (GstTypeFind * tf, const gchar * media_type)
{
  GstCaps *caps = gst_caps_new_simple (media_type, NULL, NULL);

  gst_type_find_suggest (tf, GST_TYPE_FIND_MAXIMUM, caps);
  gst_caps_unref (caps);
}

/* audio/mpeg is recognised by pbutils as an elementary audio type. That
 * matters for the parser loop scenario: parsebin exposes a terminal pad
 * instead of erroring only when it recognises the caps as elementary. */
static void
find_testparser (GstTypeFind * tf, gpointer user_data)
{
  const guint8 *p = gst_type_find_peek (tf, 0, MAGIC_LEN);

  if (p && !memcmp (p, TESTPARSER_MAGIC, MAGIC_LEN))
    suggest_one (tf, "audio/mpeg");
}

static void
find_testdemux (GstTypeFind * tf, gpointer user_data)
{
  const guint8 *p = gst_type_find_peek (tf, 0, MAGIC_LEN);

  if (p && !memcmp (p, TESTDEMUX_MAGIC, MAGIC_LEN))
    suggest_one (tf, "audio/x-testdemux");
}

static void
register_test_types (void)
{
  gst_type_find_register (NULL, "audio/mpeg",
      TEST_RANK, find_testparser, NULL, NULL, NULL, NULL);
  gst_type_find_register (NULL, "audio/x-testdemux",
      TEST_RANK, find_testdemux, NULL, NULL, NULL, NULL);
}

/***** fake parser whose sink pad is NOT named "sink" *****/

/* The parser outputs raw audio, which nothing in the test environment can
 * consume: the chain exposes as an end pad right away - the state needed
 * to exercise both the "first sink pad" pick in connect_pad and the
 * accept-caps fallback query in gst_parse_chain_accept_caps, the code
 * paths that assume an element's first sink pad may have any name.
 *
 * The src pad gets its caps at creation time. Re-analysing the chain then
 * sees fixed caps immediately; waiting for a caps event would deadlock,
 * because parsebin only replays events once the chain is exposed.
 *
 * The assertions here run on the streaming thread: check records the
 * failure, so the test reports red, but the push itself is not
 * aborted. */

typedef struct
{
  GstElement parent;
  GstPad *src;
} TestOddParser;

typedef struct
{
  GstElementClass parent_class;
} TestOddParserClass;

GType test_odd_parser_get_type (void);
G_DEFINE_TYPE (TestOddParser, test_odd_parser, GST_TYPE_ELEMENT);

static GstStaticPadTemplate odd_sink_tmpl =
GST_STATIC_PAD_TEMPLATE ("audio-sink", GST_PAD_SINK, GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("audio/mpeg"));

static GstStaticPadTemplate odd_src_tmpl =
GST_STATIC_PAD_TEMPLATE ("src", GST_PAD_SRC, GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("audio/x-raw"));

static GstFlowReturn
odd_chain (GstPad * pad, GstObject * parent, GstBuffer * buf)
{
  return gst_pad_push (((TestOddParser *) parent)->src, buf);
}

static gboolean
odd_event (GstPad * pad, GstObject * parent, GstEvent * ev)
{
  TestOddParser *self = (TestOddParser *) parent;

  if (GST_EVENT_TYPE (ev) == GST_EVENT_CAPS) {
    /* The parser's output type is fixed; do not renegotiate it. */
    gst_event_unref (ev);
    return TRUE;
  }
  return gst_pad_push_event (self->src, ev);
}

static void
test_odd_parser_init (TestOddParser * self)
{
  GstPad *sink;
  GstCaps *ocaps;

  sink = gst_pad_new_from_static_template (&odd_sink_tmpl, "audio-sink");
  gst_pad_set_chain_function (sink, odd_chain);
  gst_pad_set_event_function (sink, odd_event);
  gst_element_add_pad (GST_ELEMENT (self), sink);

  self->src = gst_pad_new_from_static_template (&odd_src_tmpl, "src");
  ocaps = gst_static_pad_template_get_caps (&odd_src_tmpl);
  gst_pad_set_caps (self->src, ocaps);
  gst_caps_unref (ocaps);
  gst_element_add_pad (GST_ELEMENT (self), self->src);
}

static void
test_odd_parser_class_init (TestOddParserClass * klass)
{
  GstElementClass *eclass = GST_ELEMENT_CLASS (klass);

  gst_element_class_set_static_metadata (eclass, "Test odd-sink parser",
      "Codec/Parser/Audio", "sink pad is named audio-sink", "test");
  gst_element_class_add_static_pad_template (eclass, &odd_sink_tmpl);
  gst_element_class_add_static_pad_template (eclass, &odd_src_tmpl);
}

/* Shared wait pair: pad-added and the demuxer's EOS fan-out complete on
 * the streaming thread and wake the test thread through it. */
static GMutex exp_lock;
static GCond exp_cond;
static gchar *scenario_tmpdir;

/***** fake demuxer: pads appear in an order exposing must undo *****/

/* The src pads are SOMETIMES templates that exist only after the demuxer
 * starts: parsebin spots a dynamic demuxer exactly that way (missing
 * SOMETIMES templates) and hooks up its pad-added machinery. */

#define SD_TEMPL(nm, capsstr) \
  static GstStaticPadTemplate sd_tmpl_##nm = \
  GST_STATIC_PAD_TEMPLATE (#nm, GST_PAD_SRC, GST_PAD_SOMETIMES, \
      GST_STATIC_CAPS (capsstr))

SD_TEMPL (u1, "application/x-testu1");
SD_TEMPL (a1, "audio/x-testflacish");
SD_TEMPL (u2, "application/x-testu2");
SD_TEMPL (v1, "video/x-testraw");
SD_TEMPL (u3, "application/x-testu3");
SD_TEMPL (v2, "video/x-testmore");

/* Pads are named after their template. */
typedef struct
{
  const gchar *stream_id;       /* NULL: pad carries no stream-id */
  GstStaticPadTemplate *tmpl;
} SortPadSpec;

/* Insertion order is scrambled. Expected exposed order after sort:
 * video (rank 1, stream-ids in lexicographic order), audio (rank 4),
 * application (rank 5). The no-id pads compare equal, so their relative
 * order is whatever the sort settles on; they are pinned below. */
static const SortPadSpec sort_specs[] = {
  {NULL, &sd_tmpl_u1},
  {"stream-a1", &sd_tmpl_a1},
  {NULL, &sd_tmpl_u2},
  {"stream-v1", &sd_tmpl_v1},
  {NULL, &sd_tmpl_u3},
  {"stream-v2", &sd_tmpl_v2},
};

#define N_SORT_PADS G_N_ELEMENTS (sort_specs)

#define EXPECTED_ORDER \
  "video/x-testraw,video/x-testmore,audio/x-testflacish," \
  "application/x-testu1,application/x-testu2,application/x-testu3,"

/* Derived from the rules in sort_end_pads(): rank by media type
 * (video, audio, other), then by stream-id. The three application pads
 * carry no stream-id and compare equal, so g_list_sort's stability
 * keeps them in creation order (u1, u2, u3). Any regression in the
 * comparator or the media-type rank ladder changes this sequence. */

typedef struct
{
  GstElement parent;
  gboolean started;
  gint fan_out_done;            /* set once every EOS push returned */
} TestSortDemux;


typedef struct
{
  GstElementClass parent_class;
} TestSortDemuxClass;

GType test_sort_demux_get_type (void);
G_DEFINE_TYPE (TestSortDemux, test_sort_demux, GST_TYPE_ELEMENT);

static GstStaticPadTemplate sd_sink_tmpl =
GST_STATIC_PAD_TEMPLATE ("sink", GST_PAD_SINK, GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("audio/x-testdemux"));

/* Pads are created during the first chain run, the way a real demuxer
 * discovers streams: gst_element_add_pad() fires pad-added, and parsebin
 * synchronously attaches its per-pad machinery before returning. Once all
 * pads exist, no-more-pads lets parsebin's group complete.
 *
 * No buffers are pushed: buffers must follow a stream-start event, and
 * the no-id pads must stay without stream-start so their exposed pads
 * hit the missing-id branch of the sort comparator. Caps and EOS are the
 * minimum that drives the chains to completion. */
static void
sd_create_pads (TestSortDemux * self)
{
  guint i;

  for (i = 0; i < N_SORT_PADS; i++) {
    const gchar *name = sort_specs[i].tmpl->name_template;
    GstPad *pad;
    GstCaps *caps;

    pad = gst_pad_new_from_static_template (sort_specs[i].tmpl, name);
    gst_element_add_pad (GST_ELEMENT (self), pad);
    /* add_pad took the creator's reference; do not unref. */

    if (sort_specs[i].stream_id) {
      GstEvent *ev = gst_event_new_stream_start (sort_specs[i].stream_id);

      fail_unless (gst_pad_push_event (pad, ev));
    }
    caps = gst_static_pad_template_get_caps (sort_specs[i].tmpl);
    fail_unless (gst_pad_push_event (pad, gst_event_new_caps (caps)));
    gst_caps_unref (caps);
  }

  gst_element_no_more_pads (GST_ELEMENT (self));
}

/* The exposed pads are blocked until the group completes inside the very
 * first EOS push, so each push releases the pad it carries and the rest
 * follow one by one. */
static void
sd_push_all_eos (TestSortDemux * self)
{
  guint i;

  for (i = 0; i < N_SORT_PADS; i++) {
    const gchar *name = sort_specs[i].tmpl->name_template;
    GstPad *pad = gst_element_get_static_pad (GST_ELEMENT (self), name);
    gboolean ok;

    fail_if (pad == NULL, "pad %s was never created", name);
    ok = gst_pad_push_event (pad, gst_event_new_eos ());
    gst_object_unref (pad);
    fail_unless (ok, "pushing EOS on %s failed", name);
  }
}

static GstFlowReturn
sd_chain (GstPad * pad, GstObject * parent, GstBuffer * buf)
{
  TestSortDemux *self = (TestSortDemux *) parent;

  if (!self->started) {
    self->started = TRUE;
    sd_create_pads (self);
  }
  gst_buffer_unref (buf);
  return GST_FLOW_OK;
}

static gboolean
sd_event (GstPad * pad, GstObject * parent, GstEvent * ev)
{
  TestSortDemux *self = (TestSortDemux *) parent;

  if (GST_EVENT_TYPE (ev) == GST_EVENT_EOS && self->started) {
    sd_push_all_eos (self);
    /* Exposing happens inside the first EOS push, so observers that
     * learned about the pads may reach teardown while this loop is still
     * mid-flight. Flag the completion and wake them through exp_cond. */
    g_atomic_int_set (&self->fan_out_done, 1);
    g_mutex_lock (&exp_lock);
    g_cond_broadcast (&exp_cond);
    g_mutex_unlock (&exp_lock);
  }
  gst_event_unref (ev);
  return TRUE;
}

static void
test_sort_demux_init (TestSortDemux * self)
{
  GstPad *sink;

  sink = gst_pad_new_from_static_template (&sd_sink_tmpl, "sink");
  gst_pad_set_chain_function (sink, sd_chain);
  gst_pad_set_event_function (sink, sd_event);
  gst_element_add_pad (GST_ELEMENT (self), sink);
}

static void
test_sort_demux_class_init (TestSortDemuxClass * klass)
{
  GstElementClass *eclass = GST_ELEMENT_CLASS (klass);

  gst_element_class_set_static_metadata (eclass, "Test sort demux",
      "Demuxer", "multi-pad demux exercising end-pad order", "test");
  gst_element_class_add_static_pad_template (eclass, &sd_sink_tmpl);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_u1);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_a1);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_u2);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_v1);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_u3);
  gst_element_class_add_static_pad_template (eclass, &sd_tmpl_v2);
}

/***** helpers *****/

typedef struct
{
  GString *media_order;         /* comma-separated media types */
  guint n_added;
} Exposed;

/* Sinks are linked the way an application links them: as a sibling of
 * parsebin (pad hierarchy check) — exposed pads need a consumer before
 * held EOS continues downstream. */
static void
on_pad_added_link (GstElement * parsebin, GstPad * pad, gpointer user_data)
{
  Exposed *exp = user_data;
  GstElement *sink, *pipeline;
  GstCaps *caps;
  const GstStructure *s;

  caps = gst_pad_get_current_caps (pad);
  if (!caps)
    caps = gst_pad_query_caps (pad, NULL);

  s = gst_caps_get_structure (caps, 0);
  g_mutex_lock (&exp_lock);
  g_string_append (exp->media_order, gst_structure_get_name (s));
  g_string_append_c (exp->media_order, ',');
  exp->n_added++;
  g_cond_broadcast (&exp_cond);
  g_mutex_unlock (&exp_lock);
  gst_caps_unref (caps);

  pipeline = GST_ELEMENT (gst_object_get_parent (GST_OBJECT (parsebin)));
  fail_if (pipeline == NULL);
  sink = gst_element_factory_make ("fakesink", NULL);
  fail_if (sink == NULL);
  /* Live-added sinks must not gate the streaming thread on preroll. */
  g_object_set (sink, "sync", FALSE, "async", FALSE, NULL);
  fail_unless (gst_bin_add (GST_BIN (pipeline), sink));
  {
    GstPad *sinkpad = gst_element_get_static_pad (sink, "sink");
    gboolean linked;

    fail_if (sinkpad == NULL);
    linked = gst_pad_link (pad, sinkpad) == GST_PAD_LINK_OK;
    gst_object_unref (sinkpad);
    fail_if (!linked, "linking exposed pad %s:%s failed",
        GST_DEBUG_PAD_NAME (pad));
  }
  /* The auto-sync during bin_add found the sink pad unlinked and skipped
   * activating it; sync again now so the pad runs in push mode. */
  fail_unless (gst_element_sync_state_with_parent (sink));
  gst_object_unref (pipeline);
}

static void
wait_for_pads (Exposed * exp, guint n, gint seconds)
{
  gint64 deadline = g_get_monotonic_time () + seconds * GST_SECOND;

  g_mutex_lock (&exp_lock);
  while (exp->n_added < n &&
      g_cond_wait_until (&exp_cond, &exp_lock, deadline));
  g_mutex_unlock (&exp_lock);
  if (exp->n_added < n)
    fail ("timeout after %d s waiting for %u pads, got %u (order so far: %s)",
        seconds, n, exp->n_added, exp->media_order->str);
}

/* The bin posts EOS once every exposed sink has one, but the demuxer's
 * last push may still be unwinding its call stack. Teardown would answer
 * that push with FLUSHING, so wait until the fan-out loop returns too. */
static void
wait_drained_and_idle (GstElement * pipeline, GstElement * parsebin)
{
  GstBus *bus = gst_element_get_bus (pipeline);
  GstMessage *msg;
  GstElement *demux;
  gint64 deadline;

  msg = gst_bus_timed_pop_filtered (bus, 10 * GST_SECOND,
      GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
  gst_object_unref (bus);
  fail_if (msg == NULL, "no EOS on the bus");
  fail_unless_equals_int (GST_MESSAGE_TYPE (msg), GST_MESSAGE_EOS);
  gst_message_unref (msg);

  /* Autoplug names the instance after the factory. */
  demux = gst_bin_get_by_name (GST_BIN (parsebin), "testsortdemux0");
  fail_if (demux == NULL);
  deadline = g_get_monotonic_time () + 10 * GST_SECOND;
  g_mutex_lock (&exp_lock);
  while (!g_atomic_int_get (&((TestSortDemux *) demux)->fan_out_done) &&
      g_cond_wait_until (&exp_cond, &exp_lock, deadline));
  fail_unless (g_atomic_int_get (&((TestSortDemux *) demux)->fan_out_done),
      "demuxer EOS fan-out did not finish");
  g_mutex_unlock (&exp_lock);
  gst_object_unref (demux);
}

/* The typefind functions peek the first MAGIC_LEN bytes; the rest of the
 * file only keeps the sources pushing. */
static gchar *
write_magic_file (const gchar * magic)
{
  gchar *path;
  guint8 body[MAGIC_FILE_SIZE] = { 0 };

  fail_unless (strlen (magic) <= MAGIC_FILE_SIZE);
  memcpy (body, magic, strlen (magic));

  path = g_build_filename (scenario_tmpdir, "input.bin", NULL);
  fail_unless (g_file_set_contents (path, (const gchar *) body,
          sizeof (body), NULL));
  return path;
}

/* filesrc on the magic file linked into parsebin; the caller keeps @path
 * and unlinks it after the pipeline reached NULL. */
static GstElement *
make_parse_pipeline (const gchar * path, GstElement ** parsebin_out)
{
  GstElement *pipeline = gst_pipeline_new ("pipeline");
  GstElement *src = gst_element_factory_make ("filesrc", "src");
  GstElement *parsebin = gst_element_factory_make ("parsebin", "parse");

  fail_if (parsebin == NULL);
  g_object_set (src, "location", path, NULL);
  gst_bin_add_many (GST_BIN (pipeline), src, parsebin, NULL);
  fail_unless (gst_element_link (src, parsebin));

  *parsebin_out = parsebin;
  return pipeline;
}

/***** tests *****/

/* Chain whose parser element has no pad named "sink": both the autoplug
 * pad pick and the accept-caps fallback must use the element's first sink
 * pad. Treating the sinkpads GList as a GstPad (the old bug) crashes or
 * fails the query here. */
GST_START_TEST (test_accept_caps_odd_sink_pad)
{
  GstElement *pipeline, *parsebin;
  GstPad *pad;
  GstQuery *q;
  GstCaps *caps;
  Exposed exp = { NULL, 0 };
  gchar *path;

  path = write_magic_file (TESTPARSER_MAGIC);
  pipeline = make_parse_pipeline (path, &parsebin);

  exp.media_order = g_string_new (NULL);
  g_signal_connect (parsebin, "pad-added", G_CALLBACK (on_pad_added_link),
      &exp);

  fail_unless (gst_element_set_state (pipeline, GST_STATE_PLAYING) !=
      GST_STATE_CHANGE_FAILURE);
  wait_for_pads (&exp, 1, 10);
  fail_unless_equals_string (exp.media_order->str, "audio/x-raw,");

  /* The chain ends in the odd parser; an accept-caps query on parsebin's
   * sink pad must reach that parser's audio-sink pad. */
  caps = gst_caps_new_simple ("audio/mpeg", NULL, NULL);
  q = gst_query_new_accept_caps (caps);
  pad = gst_element_get_static_pad (parsebin, "sink");
  fail_unless (gst_pad_query (pad, q));
  {
    gboolean result = FALSE;

    gst_query_parse_accept_caps_result (q, &result);
    fail_unless (result);
  }
  gst_object_unref (pad);
  gst_query_unref (q);
  gst_caps_unref (caps);

  fail_unless (gst_element_set_state (pipeline, GST_STATE_NULL) !=
      GST_STATE_CHANGE_FAILURE);
  g_unlink (path);
  g_free (path);
  g_string_free (exp.media_order, TRUE);
  gst_object_unref (pipeline);
}

GST_END_TEST;

/* Exposed end-pad order: media-type rank first (video, audio, other),
 * then stream-id within a rank, pads without stream-id last. The broken
 * comparator treats two no-id pads as unequal in both directions, which
 * is not a valid ordering; the broken rank ladder misplaces ANY and
 * missing caps. Either mistake changes this sequence. */
GST_START_TEST (test_exposed_order)
{
  GstElement *pipeline, *parsebin;
  Exposed exp = { NULL, 0 };
  gchar *path;

  path = write_magic_file (TESTDEMUX_MAGIC);
  pipeline = make_parse_pipeline (path, &parsebin);

  exp.media_order = g_string_new (NULL);
  g_signal_connect (parsebin, "pad-added", G_CALLBACK (on_pad_added_link),
      &exp);

  fail_unless (gst_element_set_state (pipeline, GST_STATE_PLAYING) !=
      GST_STATE_CHANGE_FAILURE);
  wait_for_pads (&exp, N_SORT_PADS, 10);
  fail_unless_equals_string (exp.media_order->str, EXPECTED_ORDER);

  wait_drained_and_idle (pipeline, parsebin);

  fail_unless (gst_element_set_state (pipeline, GST_STATE_NULL) !=
      GST_STATE_CHANGE_FAILURE);
  g_unlink (path);
  g_free (path);
  g_string_free (exp.media_order, TRUE);
  gst_object_unref (pipeline);
}

GST_END_TEST;

/* Every test drives a pipeline the same way, and the streaming threads
 * need the wait pair freshly initialized around each run. The types and
 * fake elements are process-wide: register them once. Re-registering
 * replaces the factory and restarts its instance counter, and the name
 * lookup in wait_drained_and_idle ("testsortdemux0") assumes one
 * stable factory. */
static void
scenario_setup (void)
{
  static gsize once = 0;

  scenario_tmpdir = g_dir_make_tmp ("parsebin-scenarios-XXXXXX", NULL);
  fail_if (scenario_tmpdir == NULL);

  g_mutex_init (&exp_lock);
  g_cond_init (&exp_cond);
  if (g_once_init_enter (&once)) {
    register_test_types ();
    fail_unless (gst_element_register (NULL, "testoddparser", TEST_RANK,
            test_odd_parser_get_type ()));
    fail_unless (gst_element_register (NULL, "testsortdemux", TEST_RANK,
            test_sort_demux_get_type ()));
    g_once_init_leave (&once, 1);
  }
}

static void
scenario_teardown (void)
{
  gchar *file = g_build_filename (scenario_tmpdir, "input.bin", NULL);

  /* Tests unlink their input; this also cleans up after a failed one. */
  g_unlink (file);
  g_free (file);
  g_rmdir (scenario_tmpdir);
  g_free (scenario_tmpdir);

  g_mutex_clear (&exp_lock);
  g_cond_clear (&exp_cond);
}

static Suite *
parsebin_scenarios_suite (void)
{
  Suite *s = suite_create ("parsebin-scenarios");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_add_checked_fixture (tc_chain, scenario_setup, scenario_teardown);
  tcase_add_test (tc_chain, test_accept_caps_odd_sink_pad);
  tcase_add_test (tc_chain, test_exposed_order);

  return s;
}

GST_CHECK_MAIN (parsebin_scenarios);

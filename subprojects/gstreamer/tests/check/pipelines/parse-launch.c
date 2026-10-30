/* GStreamer gst_parse_launch unit tests
 * Copyright (C) <2005> Thomas Vander Stichele <thomas at apestaart dot org>
 * Copyright (C) <2008> Tim-Philipp Müller <tim centricular net>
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
#  include "config.h"
#endif

#include <gst/check/gstcheck.h>

#define GST_TYPE_PARSE_TEST_ELEMENT (gst_parse_test_element_get_type())
static GType gst_parse_test_element_get_type (void);

static GstElement *
setup_pipeline (const gchar * pipe_descr)
{
  GstElement *pipeline;
  GError *error = NULL;

  GST_DEBUG ("creating [%s] setup_pipeline", pipe_descr);

  pipeline = gst_parse_launch (pipe_descr, &error);

  GST_DEBUG ("created [%s] setup_pipeline", pipe_descr);

  if (error != NULL) {
    fail_if (error != NULL, "Error parsing pipeline %s: %s", pipe_descr,
        error->message);
    g_error_free (error);
  }
  fail_unless (pipeline != NULL, "Failed to create pipeline %s", pipe_descr);
  /* Newly returned object should be floating reffed */
  fail_unless (g_object_is_floating (pipeline));
  g_assert_cmpuint (G_OBJECT (pipeline)->ref_count, ==, 1);
  return pipeline;
}

static void
expected_fail_pipe (const gchar * pipe_descr)
{
  GstElement *pipeline;
  GError *error = NULL;

#ifndef GST_DISABLE_GST_DEBUG
  gst_debug_set_default_threshold (GST_LEVEL_NONE);
#endif

  pipeline = gst_parse_launch (pipe_descr, &error);
  fail_unless (pipeline == NULL || error != NULL,
      "Expected failure pipeline %s: succeeded!", pipe_descr);
  g_error_free (error);

  /* We get a pipeline back even when parsing has failed, sometimes! */
  if (pipeline)
    gst_object_unref (pipeline);
}

static void
check_pipeline_runs (GstElement * p)
{
  GstStateChangeReturn ret;

  /* Check that the pipeline changes state to PAUSED and back to NULL */
  ret = gst_element_set_state (p, GST_STATE_PAUSED);
  if (ret == GST_STATE_CHANGE_ASYNC)
    ret = gst_element_get_state (p, NULL, NULL, GST_CLOCK_TIME_NONE);
  fail_unless (ret != GST_STATE_CHANGE_FAILURE,
      "Could not set pipeline to paused");

  ret = gst_element_set_state (p, GST_STATE_NULL);
  if (ret == GST_STATE_CHANGE_ASYNC)
    ret = gst_element_get_state (p, NULL, NULL, GST_CLOCK_TIME_NONE);
  fail_unless (ret != GST_STATE_CHANGE_FAILURE,
      "Could not set pipeline to null");
}

static const gchar *test_lines[] = {
  "filesrc location=music.mp3 ! identity silent=true ! fakesink silent=true",
  "filesrc location=music.ogg ! tee ! identity silent=true ! identity silent=true ! fakesink silent=true",
  "filesrc location=http://domain.com/music.mp3 ! identity silent=true ! fakesink silent=true",
  "filesrc location=movie.avi ! tee name=demuxer ! ( queue ! identity silent=true ! fakesink silent=true ) ( demuxer. ! queue ! identity silent=true ! fakesink silent=true )",
  "fakesrc ! video/x-raw ! fakesink silent=true",
  "fakesrc !   video/raw,  format=(string)YUY2; video/raw, format=(string)YV12 ! fakesink silent=true",
  "fakesrc ! audio/x-raw, width=[16,  32], depth={16, 24, 32}, signed=TRUE ! fakesink silent=true",
  "fakesrc ! identity silent=true ! identity silent=true ! identity silent=true ! fakesink silent=true",
  "fakesrc name=100 fakesink name=101 silent=true 100. ! 101.", /* linking with named reference on both sides */
  "fakesrc ! 1__dentity ! fakesink silent=true",        /* using a freshly registered element type */
  "fakesrc ! tee name=t  t.src_12 ! queue ! fakesink  t.src_3 ! queue ! fakesink",
  "( fakesrc ) ! fakesink",     /* ghostPad creation on-the-fly, infix notation link */
  "( fakesrc name=dasrc ) dasrc. ! fakesink",   /* ghostPad creation on-the-fly, named link */
/*  "(name=mabin fakesrc) mabin. ! fakesink", FIXME: linking to named bin does not work yet */
/*  "(name=mabin name=yoyo fakesrc) yoyo. ! fakesink", FIXME: linking to named bin does not work yet  */
  "deepsrc. ! fakesink fakesrc  ! ( identity ! ( identity ! (  identity name=deepsrc ) ) )",    /* deep name resolution, multilevel ghostpad creation */
  "fakesrc : fakesink",         /* linking all matching pads */
  "fakesrc : video/x-all : fakesink",   /* linking all matching pads with filter */
  "fakesrc ! video/x-all : fakesink",   /* linking all matching pads with filter */
  "fakesrc : video/x-all ! fakesink",   /* linking all matching pads with filter */
  "fakesrc ! audio/x-opus, channel-mapping=(int)<0, 1> ! fakesink silent=true", /* array in capsfilter */
  "fakesrc ! audio/x-opus, channel-mapping=(int)<0,\\ 1> ! fakesink silent=true",       /* array in capsfilter with escaped spaces */
  "fakesrc ! capsfilter caps=\"audio/x-opus, channel-mapping=(int)<0, 1>\" ! fakesink silent=true",     /* array in explicit capsfilter */
  "fakesrc ! capsfilter caps=\"audio/x-opus, channel-mapping=(int)<0,\\ 1>\" ! fakesink silent=true",   /* array in explicit capsfilter with escaped spaces */
  NULL
};

GST_START_TEST (test_launch_lines)
{
  GstElement *pipeline;
  const gchar **s;
  GType type;
  GstElementFactory *efac;

  efac = gst_element_factory_find ("identity");
  fail_unless (efac != NULL);
  efac =
      GST_ELEMENT_FACTORY (gst_plugin_feature_load (GST_PLUGIN_FEATURE (efac)));
  fail_unless (efac != NULL);
  type = gst_element_factory_get_element_type (efac);
  fail_unless (type != 0);
  gst_object_unref (efac);
  gst_object_unref (efac);
  fail_unless (gst_element_register (NULL, "1__dentity", GST_RANK_NONE, type));

  for (s = test_lines; *s != NULL; s++) {
    pipeline = setup_pipeline (*s);
    gst_object_unref (pipeline);
  }
}

GST_END_TEST;

#define PIPELINE1  "fakesrc"
#define PIPELINE2  "fakesrc name=donald num-buffers= 27 silent =TruE sizetype = 3 data=   Subbuffer\\ data"
#define PIPELINE3  "fakesrc identity silent=true fakesink silent=true"
#define PIPELINE4  "fakesrc num-buffers=4 .src ! identity silent=true !.sink identity silent=true .src ! .sink fakesink silent=true"
#define PIPELINE5  "fakesrc num-buffers=4 name=src identity silent=true name=id1 identity silent=true name = id2 fakesink silent=true name =sink src. ! id1. id1.! id2.sink id2.src!sink.sink"
#define PIPELINE6  "pipeline.(name=\"john\" fakesrc num-buffers=4 ! ( bin. (  queue ! identity silent=true !( queue ! fakesink silent=true )) ))"
#define PIPELINE7  "fakesrc num-buffers=4 ! tee name=tee .src_%u ! queue ! fakesink silent=true tee.src_%u ! queue ! fakesink silent=true queue name =\"foo\" ! fakesink silent=true tee.src_%u ! foo."
/* aggregator is borked
 * #define PIPELINE8  "fakesrc num-buffers=4 ! tee name=tee1 .src0,src1 ! .sink0, sink1 aggregator ! fakesink silent=true"
 * */
#define PIPELINE8  "fakesrc num-buffers=4 ! fakesink silent=true"
#define PIPELINE9  "fakesrc num-buffers=4 ! test. fakesink silent=true name=test"
#define PIPELINE10 "( fakesrc num-buffers=\"4\"  ) ! identity silent=true ! fakesink silent=true"
#define PIPELINE11 "fakesink silent=true name = sink identity silent=true name=id ( fakesrc num-buffers=\"4\" ! id. ) id. ! sink."
#define PIPELINE12 "file:///tmp/test.file ! fakesink silent=true"
#define PIPELINE13 "fakesrc ! file:///tmp/test.file"
#define PIPELINE14 "capsfilter caps=application/x-rtp,sprop-parameter-sets=(string)\"x\\,x\""
#define PIPELINE15 "capsfilter caps=application/x-rtp,sprop-parameter-sets=(string)\"x\\\"x\\,x\""

GST_START_TEST (test_launch_lines2)
{
  GstElement *cur;
  gint i;
  gboolean b;
  gchar *s = NULL;

  /**
   * checks:
   * - specifying an element works :)
   * - if only 1 element is requested, no bin is returned, but the element
   */
  cur = setup_pipeline (PIPELINE1);
  fail_unless (G_OBJECT_TYPE (cur) == g_type_from_name ("GstFakeSrc"),
      "parse_launch did not produce a fakesrc");
  gst_object_unref (cur);

  /**
   * checks:
   * - properties works
   * - string, int, boolean and enums can be properly set
   * - first test of escaping strings
   */
  cur = setup_pipeline (PIPELINE2);
  g_object_get (G_OBJECT (cur), "name", &s, "num-buffers", &i,
      "silent", &b, NULL);
  fail_if (s == NULL, "name was NULL");
  fail_unless (strcmp (s, "donald") == 0, "fakesrc name was not 'donald'");
  fail_unless (i == 27, "num-buffers was not 27");
  fail_unless (b == TRUE, "silent was not TRUE");
  g_free (s);

  g_object_get (G_OBJECT (cur), "sizetype", &i, NULL);
  fail_unless (i == 3, "sizetype != 3");

  g_object_get (G_OBJECT (cur), "data", &i, NULL);
  fail_unless (i == 2, "data != 2");
  gst_object_unref (cur);

  /**
   * checks:
   * - specifying multiple elements without links works
   * - if multiple toplevel elements exist, a pipeline is returned
   */
  cur = setup_pipeline (PIPELINE3);
  fail_unless (GST_BIN_NUMCHILDREN (cur) == 3,
      "Pipeline does not contain 3 children");
  gst_object_unref (cur);

  /**
   * checks:
   * - test default link "!"
   * - test if specifying pads on links works
   */
  cur = setup_pipeline (PIPELINE4);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - test if appending the links works, too
   * - check if the pipeline constructed works the same as the one before (how?)
   */
  cur = setup_pipeline (PIPELINE5);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - test various types of bins
   * - test if linking across bins works
   * - test if escaping strings works
   */
  cur = setup_pipeline (PIPELINE6);
  /* FIXME: valgrind finds element later */
  fail_unless (GST_IS_PIPELINE (cur), "Parse did not produce a pipeline");
  g_object_get (G_OBJECT (cur), "name", &s, NULL);
  fail_if (s == NULL, "name was NULL");
  fail_unless (strcmp (s, "john") == 0, "Name was not 'john'");
  g_free (s);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - test request pads
   */
  cur = setup_pipeline (PIPELINE7);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - multiple pads on 1 link
   */
  cur = setup_pipeline (PIPELINE8);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - failed in grammar.y cvs version 1.17
   */
  cur = setup_pipeline (PIPELINE9);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - failed in grammar.y cvs version 1.17
   */
  cur = setup_pipeline (PIPELINE10);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - failed in grammar.y cvs version 1.18
   */
  cur = setup_pipeline (PIPELINE11);
  check_pipeline_runs (cur);
  gst_object_unref (cur);

  /**
   * checks:
   * - URI detection works
   */
  cur = setup_pipeline (PIPELINE12);
  gst_object_unref (cur);

  /** * checks:
   * - URI sink detection works
   */
  cur = setup_pipeline (PIPELINE13);
  gst_object_unref (cur);

  /**
   * Checks if characters inside quotes are not escaped.
  */
  cur = setup_pipeline (PIPELINE14);
  gst_object_unref (cur);

  /**
   * Checks if escaped quotes inside quotes are not treated as end string quotes.
   * This would make the rest of characters to be escaped incorrectly.
   */
  cur = setup_pipeline (PIPELINE15);
  gst_object_unref (cur);
}

GST_END_TEST;

static const gchar *expected_failures[] = {
  /* checks: fails because a=b. is not a valid element reference in parse.l */
  "fakesrc num-buffers=4 name=\"a=b\"  a=b. ! fakesink silent=true",
  /* checks: Error branch for a non-deserialisable property value */
  "filesrc blocksize=absdff",
  /* checks: That broken caps which don't parse can't create a pipeline */
  "fakesrc ! video/raw,format=(antwerp)monkeys ! fakesink silent=true",
  /* checks: Empty pipeline is invalid */
  "",
  /* checks: Link without sink element fails */
  "fakesrc ! ",
  /* checks: Link without src element fails */
  " ! fakesink silent=true",
  /* checks: Source URI for which no element exists is a failure */
  "borky://fdaffd ! fakesink silent=true",
  /* checks: Sink URI for which no element exists is a failure */
  "fakesrc ! borky://fdaffd",
  /* checks: Referencing non-existent source element by name can't link */
  "fakesrc name=src fakesink silent=true name=sink noexiste. ! sink.",
  /* checks: Referencing non-existent sink element by name can't link */
  "fakesrc name=src fakesink silent=true name=sink src. ! noexiste.",
  /* checks: Can't link 2 elements that only have sink pads */
  "fakesink silent=true ! fakesink silent=true",
  /* checks multi-chain link without src element fails. */
  "! identity silent=true ! identity silent=true ! fakesink silent=true",
  /* Empty bin not allowed */
  "bin.( )",
  /* bin with non-existent element counts as empty, and not allowed */
  "bin.( non_existent_element )",
  /* bin with an element, assignments and then a syntax error */
  "( filesrc blocksize=4 location=/dev/null @ )",
  /* bin linking with the ! inside the bin and no ! outside */
  "( fakesrc num-buffers=\"4\" ! ) identity silent=true ! fakesink silent=true",
  /* bins with linking without ! */
  /* FIXME: one element leaks as reported by valgrind */
  "pipeline.(name=\"john\" fakesrc num-buffers=4 ( bin. ( ! queue ! identity silent=true !( queue ! fakesink silent=true )) ))",
  /* non-existent bin-type containing already created elements */
  "coffeebin.( fakesrc ! identity ! fakesink )",
  /* non-existent bin-type in pipeline */
  "fakesrc ! coffeebin.( identity ) ! fakesink",
  /* unexpected pad references Part I */
  "fakesrc ! .ch0 .ch1 fakesink",
  /* unexpected pad references Part II */
  "fakesrc .ch0 .ch1 !  fakesink",
  /* unexpected pad references Part III */
  "(fakesrc .ch1) !  fakesink",
  /* unexpected full reference, I */
  "(fakesrc name=s  s.ch1) !  fakesink",
  /* unexpected full reference, II */
  "s.ch1 fakesrc ! fakesink",
  /* unexpected full reference, III */
  "fakesrc ! fakesink s.ch1",
  /* unlinked src/sink URI */
  "http://eff.org fakesrc ! fakesink",
  /* unbalanced brackets */
  "(", ")", ")  (",
  /* END: */
  NULL
};

GST_START_TEST (expected_to_fail_pipes)
{
  const gchar **s;

  for (s = expected_failures; *s != NULL; s++) {
    GST_ERROR ("Running %s", *s);
    expected_fail_pipe (*s);
  }
}

GST_END_TEST;

static const gchar *leaking_failures[] = {
  /* checks: Invalid pipeline syntax fails */
  "fakesrc ! identity silent=true ! sgsdfagfd @ gfdgfdsgfsgSF",
  /* checks: Attempting to link to a non-existent pad on an element 
   * created via URI handler should fail */
  "fakesrc ! .foo file:///dev/null",
  /* checks: That requesting an element which doesn't exist doesn't work */
  "error-does-not-exist-src",
  NULL
};

/* These don't seem to leak any longer? */
GST_START_TEST (leaking_fail_pipes)
{
  const gchar **s;

  for (s = leaking_failures; *s != NULL; s++) {
    GST_INFO ("Trying pipe: %s", *s);
    expected_fail_pipe (*s);
  }
}

GST_END_TEST;

/* Helper function to test delayed linking support in parse_launch by creating
 * a test element based on bin, which contains a fakesrc and a sometimes 
 * pad-template, and trying to link to a fakesink. When the bin transitions
 * to paused it adds a pad, which should get linked to the fakesink */
static void
run_delayed_test (const gchar * pipe_str, const gchar * peer,
    gboolean expect_link)
{
  GstElement *pipe, *src, *sink;
  GstPad *srcpad, *sinkpad, *peerpad = NULL;
  GstStateChangeReturn ret;

  pipe = setup_pipeline (pipe_str);

  src = gst_bin_get_by_name (GST_BIN (pipe), "src");
  fail_if (src == NULL, "Test source element was not created");

  sink = gst_bin_get_by_name (GST_BIN (pipe), "sink");
  fail_if (sink == NULL, "Test sink element was not created");

  /* The src should not yet have a src pad */
  srcpad = gst_element_get_static_pad (src, "src");
  fail_unless (srcpad == NULL, "Source element already has a source pad");

  /* Set the state to PAUSED and wait until the src at least reaches that
   * state */
  ret = gst_element_set_state (pipe, GST_STATE_PAUSED);

  if (expect_link) {
    fail_if (ret == GST_STATE_CHANGE_FAILURE);
  } else {
    fail_unless (ret == GST_STATE_CHANGE_FAILURE
        || ret == GST_STATE_CHANGE_ASYNC);
  }

  ret = gst_element_get_state (pipe, NULL, NULL, GST_CLOCK_TIME_NONE);

  if (expect_link) {
    fail_if (ret == GST_STATE_CHANGE_FAILURE);
  } else {
    fail_unless (ret == GST_STATE_CHANGE_FAILURE);
  }

  /* Now, the source element should have a src pad, and if "peer" was passed, 
   * then the src pad should have gotten linked to the 'sink' pad of that 
   * peer */
  srcpad = gst_element_get_static_pad (src, "src");
  fail_if (srcpad == NULL, "Source element did not create source pad");

  peerpad = gst_pad_get_peer (srcpad);

  if (expect_link == TRUE) {
    fail_if (peerpad == NULL, "Source element pad did not get linked");
  } else {
    fail_if (peerpad != NULL,
        "Source element pad got linked but should not have");
  }
  if (peerpad != NULL)
    gst_object_unref (peerpad);

  if (peer != NULL) {
    GstElement *peer_elem = gst_bin_get_by_name (GST_BIN (pipe), peer);

    fail_if (peer_elem == NULL, "Could not retrieve peer %s", peer);

    sinkpad = gst_element_get_static_pad (peer_elem, "sink");
    gst_object_unref (peer_elem);
    fail_if (sinkpad == NULL, "Peer element did not have a 'sink' pad");

    fail_unless (peerpad == sinkpad,
        "Source src pad got connected to the wrong peer");
    gst_object_unref (sinkpad);
  }

  gst_object_unref (srcpad);

  gst_object_unref (src);
  gst_object_unref (sink);

  gst_element_set_state (pipe, GST_STATE_NULL);
  gst_object_unref (pipe);
}

GST_START_TEST (delayed_link)
{
  fail_unless (gst_element_register (NULL, "parsetestelement",
          GST_RANK_NONE, GST_TYPE_PARSE_TEST_ELEMENT));

  /* This tests the delayed linking support in parse_launch by creating
   * a test element based on bin, which contains a fakesrc and a sometimes 
   * pad-template, and trying to link to a fakesink. When the bin transitions
   * to paused it adds a pad, which should get linked to the fakesink */
  run_delayed_test
      ("parsetestelement name=src ! fakesink silent=true name=sink", "sink",
      TRUE);
  /* FIXME: valgrind finds one element */

  /* Test, but this time specifying both pad names */
  run_delayed_test ("parsetestelement name=src .src ! "
      ".sink fakesink silent=true name=sink", "sink", TRUE);
  /* FIXME: valgrind finds one element */

  /* Now try with a caps filter, but not testing that
   * the peerpad == sinkpad, because the peer will actually
   * be a capsfilter */
  run_delayed_test ("parsetestelement name=src ! application/x-test-caps ! "
      "fakesink silent=true name=sink", NULL, TRUE);

  /* Now try with mutually exclusive caps filters that 
   * will prevent linking, but only once gets around to happening -
   * ie, the pipeline should create ok but fail to change state */
  run_delayed_test ("parsetestelement name=src ! application/x-test-caps ! "
      "identity silent=true ! application/x-other-caps ! "
      "fakesink silent=true name=sink silent=true", NULL, FALSE);
}

GST_END_TEST;

typedef struct _GstParseTestElement
{
  GstBin parent;

  GstElement *fakesrc;
  guint uint_prop;
} GstParseTestElement;

enum
{
  PROP_0,
  PROP_UINT_PROP,
};

typedef struct _GstParseTestElementClass
{
  GstBinClass parent;
} GstParseTestElementClass;

static GstStaticPadTemplate test_element_pad_template =
GST_STATIC_PAD_TEMPLATE ("src", GST_PAD_SRC,
    GST_PAD_SOMETIMES, GST_STATIC_CAPS ("application/x-test-caps"));
#define gst_parse_test_element_parent_class parent_class
G_DEFINE_TYPE (GstParseTestElement, gst_parse_test_element, GST_TYPE_BIN);

static GstStateChangeReturn
gst_parse_test_element_change_state (GstElement * element,
    GstStateChange transition);

static void
gst_parse_test_element_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  GstParseTestElement *src = (GstParseTestElement *) object;

  switch (prop_id) {
    case PROP_UINT_PROP:
      src->uint_prop = g_value_get_uint (value);
      break;
    default:
      G_OBJECT_CLASS (parent_class)->set_property (object, prop_id, value,
          pspec);
      break;
  }
}

static void
gst_parse_test_element_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec)
{
  GstParseTestElement *src = (GstParseTestElement *) object;

  switch (prop_id) {
    case PROP_UINT_PROP:
      g_value_set_uint (value, src->uint_prop);
      break;
    default:
      G_OBJECT_CLASS (parent_class)->get_property (object, prop_id, value,
          pspec);
      break;
  }
}

static void
gst_parse_test_element_class_init (GstParseTestElementClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  GstElementClass *gstelement_class = GST_ELEMENT_CLASS (klass);

  gobject_class->set_property = gst_parse_test_element_set_property;
  gobject_class->get_property = gst_parse_test_element_get_property;

  g_object_class_install_property (gobject_class, PROP_UINT_PROP,
      g_param_spec_uint ("uint-prop", "Uint property",
          "Property with a narrow range for parse tests", 0, 100, 0,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

  gst_element_class_add_static_pad_template (gstelement_class,
      &test_element_pad_template);

  gst_element_class_set_metadata (gstelement_class,
      "Test element for parse launch tests", "Source",
      "Test element for parse launch tests in core",
      "GStreamer Devel <gstreamer-devel@lists.sf.net>");

  gstelement_class->change_state = gst_parse_test_element_change_state;
}

static void
gst_parse_test_element_init (GstParseTestElement * src)
{
  /* Create a fakesrc and add it to ourselves */
  src->fakesrc = gst_element_factory_make ("fakesrc", NULL);
  if (src->fakesrc)
    gst_bin_add (GST_BIN (src), src->fakesrc);
}

static GstStateChangeReturn
gst_parse_test_element_change_state (GstElement * element,
    GstStateChange transition)
{
  GstParseTestElement *src = (GstParseTestElement *) element;

  if (transition == GST_STATE_CHANGE_READY_TO_PAUSED) {
    /* Add our pad */
    GstPad *pad;
    GstPad *ghost;

    if (src->fakesrc == NULL)
      return GST_STATE_CHANGE_FAILURE;

    pad = gst_element_get_static_pad (src->fakesrc, "src");
    if (pad == NULL)
      return GST_STATE_CHANGE_FAILURE;

    ghost = gst_ghost_pad_new ("src", pad);
    fail_if (ghost == NULL, "Failed to create ghost pad");
    /* activate and add */
    gst_pad_set_active (ghost, TRUE);
    gst_element_add_pad (GST_ELEMENT (src), ghost);
    gst_object_unref (pad);
  }

  return GST_ELEMENT_CLASS (parent_class)->change_state (element, transition);
}

/* A bin with its own sink/src ghost pads on an internal identity, which
 * keeps the children added from a parse description out of the datapath */
typedef struct _GstParseManagedBin
{
  GstBin parent;
} GstParseManagedBin;

typedef struct _GstParseManagedBinClass
{
  GstBinClass parent;
} GstParseManagedBinClass;

static GType gst_parse_managed_bin_get_type (void);
G_DEFINE_TYPE (GstParseManagedBin, gst_parse_managed_bin, GST_TYPE_BIN);

static void
gst_parse_managed_bin_class_init (GstParseManagedBinClass * klass)
{
  gst_element_class_set_metadata (GST_ELEMENT_CLASS (klass),
      "Managed bin for parse launch tests", "Generic",
      "Test bin managing its own pads for parse launch tests in core",
      "GStreamer Devel <gstreamer-devel@lists.sf.net>");
}

static void
gst_parse_managed_bin_init (GstParseManagedBin * self)
{
  GstElement *identity = gst_element_factory_make ("identity", "internal");
  GstPad *pad;

  GST_OBJECT_FLAG_SET (self, GST_BIN_FLAG_NO_AUTO_GHOSTPADS);
  gst_bin_add (GST_BIN (self), identity);

  pad = gst_element_get_static_pad (identity, "sink");
  gst_element_add_pad (GST_ELEMENT (self), gst_ghost_pad_new ("sink", pad));
  gst_object_unref (pad);
  pad = gst_element_get_static_pad (identity, "src");
  gst_element_add_pad (GST_ELEMENT (self), gst_ghost_pad_new ("src", pad));
  gst_object_unref (pad);
}

GST_START_TEST (test_bin_no_auto_ghostpads)
{
  GstElement *pipeline, *src, *sink, *bin, *child;
  GstPad *pad, *peer, *binpad;
  GstBus *bus;
  GstMessage *msg;

  fail_unless (gst_element_register (NULL, "parsemanagedbin",
          GST_RANK_NONE, gst_parse_managed_bin_get_type ()));

  pipeline = setup_pipeline ("fakesrc num-buffers=4 name=src ! "
      "parsemanagedbin.( name=bin identity name=child ) ! "
      "fakesink name=sink");

  src = gst_bin_get_by_name (GST_BIN (pipeline), "src");
  sink = gst_bin_get_by_name (GST_BIN (pipeline), "sink");
  bin = gst_bin_get_by_name (GST_BIN (pipeline), "bin");
  child = gst_bin_get_by_name (GST_BIN (bin), "child");
  fail_unless (src && sink && bin && child);
  fail_unless (GST_OBJECT_PARENT (child) == GST_OBJECT (bin));

  /* The outer graph is linked to the bin's own pads */
  pad = gst_element_get_static_pad (src, "src");
  peer = gst_pad_get_peer (pad);
  binpad = gst_element_get_static_pad (bin, "sink");
  fail_unless (peer == binpad);
  gst_object_unref (binpad);
  gst_object_unref (peer);
  gst_object_unref (pad);

  pad = gst_element_get_static_pad (sink, "sink");
  peer = gst_pad_get_peer (pad);
  binpad = gst_element_get_static_pad (bin, "src");
  fail_unless (peer == binpad);
  gst_object_unref (binpad);
  gst_object_unref (peer);
  gst_object_unref (pad);

  /* ... and the child is not in the datapath */
  pad = gst_element_get_static_pad (child, "sink");
  fail_if (gst_pad_is_linked (pad));
  gst_object_unref (pad);
  pad = gst_element_get_static_pad (child, "src");
  fail_if (gst_pad_is_linked (pad));
  gst_object_unref (pad);

  fail_unless_equals_int (gst_element_set_state (pipeline, GST_STATE_PLAYING),
      GST_STATE_CHANGE_ASYNC);
  bus = gst_element_get_bus (pipeline);
  msg = gst_bus_timed_pop_filtered (bus, GST_CLOCK_TIME_NONE,
      GST_MESSAGE_EOS | GST_MESSAGE_ERROR);
  fail_unless_equals_int (GST_MESSAGE_TYPE (msg), GST_MESSAGE_EOS);
  gst_message_unref (msg);
  gst_object_unref (bus);

  gst_element_set_state (pipeline, GST_STATE_NULL);
  gst_object_unref (child);
  gst_object_unref (bin);
  gst_object_unref (sink);
  gst_object_unref (src);
  gst_object_unref (pipeline);
}

GST_END_TEST;

static void
check_ghost_target (GstElement * bin, const gchar * pad_name,
    GstElement * expected_target_parent)
{
  GstPad *ghost, *target, *expected_target;

  ghost = gst_element_get_static_pad (bin, pad_name);
  fail_unless (ghost != NULL && GST_IS_GHOST_PAD (ghost));
  target = gst_ghost_pad_get_target (GST_GHOST_PAD (ghost));
  expected_target = gst_element_get_static_pad (expected_target_parent,
      pad_name);
  fail_unless (target == expected_target);
  gst_object_unref (expected_target);
  gst_object_unref (target);
  gst_object_unref (ghost);
}

GST_START_TEST (test_bin_no_auto_ghostpads_parse_bin)
{
  GstElement *parsed_bin, *first, *last, *unused_child;
  GstPad *pad;
  GError *err = NULL;

  fail_unless (gst_element_register (NULL, "parsemanagedbin",
          GST_RANK_NONE, gst_parse_managed_bin_get_type ()));

  parsed_bin = gst_parse_bin_from_description ("identity name=first ! "
      "parsemanagedbin.( identity name=unused_child ) ! identity name=last",
      TRUE, &err);
  fail_unless (parsed_bin != NULL && err == NULL);

  first = gst_bin_get_by_name (GST_BIN (parsed_bin), "first");
  last = gst_bin_get_by_name (GST_BIN (parsed_bin), "last");
  unused_child = gst_bin_get_by_name (GST_BIN (parsed_bin), "unused_child");
  fail_unless (first && last && unused_child);

  /* The child kept out of the datapath is not linked, and not ghosted */
  check_ghost_target (parsed_bin, "sink", first);
  check_ghost_target (parsed_bin, "src", last);

  pad = gst_element_get_static_pad (unused_child, "sink");
  fail_if (gst_pad_is_linked (pad));
  gst_object_unref (pad);
  pad = gst_element_get_static_pad (unused_child, "src");
  fail_if (gst_pad_is_linked (pad));
  gst_object_unref (pad);

  gst_object_unref (unused_child);
  gst_object_unref (last);
  gst_object_unref (first);
  gst_object_unref (parsed_bin);
}

GST_END_TEST;

static void
check_property_rejected (const gchar * descr)
{
  GstElement *pipeline;
  GError *error = NULL;

  pipeline = gst_parse_launch_full (descr, NULL, GST_PARSE_FLAG_FATAL_ERRORS,
      &error);
  fail_unless (pipeline == NULL, "expected \"%s\" to be rejected", descr);
  fail_unless (error != NULL, "expected an error for \"%s\"", descr);
  fail_unless_equals_int (error->code, GST_PARSE_ERROR_COULD_NOT_SET_PROPERTY);
  g_error_free (error);
}

static void
check_property_accepted (const gchar * descr)
{
  GstElement *pipeline;
  GError *error = NULL;

  pipeline = gst_parse_launch_full (descr, NULL, GST_PARSE_FLAG_FATAL_ERRORS,
      &error);
  fail_unless (error == NULL, "unexpected error for \"%s\": %s", descr,
      error ? error->message : "");
  fail_unless (pipeline != NULL, "expected \"%s\" to be accepted", descr);
  gst_object_unref (pipeline);
}

GST_START_TEST (test_property_range)
{
  fail_unless (gst_element_register (NULL, "parsetestelement",
          GST_RANK_NONE, GST_TYPE_PARSE_TEST_ELEMENT));

  /* int outside the range of the property */
  check_property_rejected ("fakesrc sizemin=-1 ! fakesink");
  check_property_accepted ("fakesrc sizemin=4 ! fakesink");

  /* uint outside the range of the property */
  check_property_rejected ("parsetestelement uint-prop=101");
  check_property_accepted ("parsetestelement uint-prop=100");

  /* string: a normal value is accepted */
  check_property_accepted ("parsetestelement name=parse-test");

  /* boolean: only valid values are accepted */
  check_property_accepted ("fakesink silent=true");
  check_property_rejected ("fakesink silent=notabool");

  /* enum: only defined values are accepted */
  check_property_accepted ("fakesrc sizetype=random");
  check_property_rejected ("fakesrc sizetype=999");

  /* float outside the range of the property */
  check_property_rejected ("identity drop-probability=2.0");
  check_property_accepted ("identity drop-probability=1.0");
}

GST_END_TEST;

GST_START_TEST (test_missing_elements)
{
  GstParseContext *ctx;
  GstElement *element;
  GError *err = NULL;
  gchar **arr;

  /* avoid misleading 'no such element' error debug messages when using cvs */
  if (!g_getenv ("GST_DEBUG"))
    gst_debug_set_default_threshold (GST_LEVEL_NONE);

  /* one missing element */
  ctx = gst_parse_context_new ();
  element = gst_parse_launch_full ("fakesrc ! coffeesink", ctx,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_NO_SUCH_ELEMENT);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  arr = gst_parse_context_get_missing_elements (ctx);
  fail_unless (arr != NULL, "expected missing elements");
  fail_unless_equals_string (arr[0], "coffeesink");
  fail_unless (arr[1] == NULL);
  g_strfreev (arr);
  gst_parse_context_free (ctx);
  g_error_free (err);
  err = NULL;

  /* multiple missing elements */
  ctx = gst_parse_context_new ();
  element = gst_parse_launch_full ("fakesrc ! bogusenc ! identity ! goomux ! "
      "fakesink", ctx, GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_NO_SUCH_ELEMENT);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  arr = gst_parse_context_get_missing_elements (ctx);
  fail_unless (arr != NULL, "expected missing elements");
  fail_unless_equals_string (arr[0], "bogusenc");
  fail_unless_equals_string (arr[1], "goomux");
  fail_unless (arr[2] == NULL);
  g_strfreev (arr);
  gst_parse_context_free (ctx);
  g_error_free (err);
  err = NULL;

  /* multiple missing elements, different link pattern */
  ctx = gst_parse_context_new ();
  element = gst_parse_launch_full ("fakesrc ! bogusenc ! mux.sink "
      "blahsrc ! goomux name=mux ! fakesink   fakesrc ! goosink", ctx,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_NO_SUCH_ELEMENT);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  arr = gst_parse_context_get_missing_elements (ctx);
  fail_unless (arr != NULL, "expected missing elements");
  fail_unless_equals_string (arr[0], "bogusenc");
  fail_unless_equals_string (arr[1], "blahsrc");
  fail_unless_equals_string (arr[2], "goomux");
  fail_unless_equals_string (arr[3], "goosink");
  fail_unless (arr[4] == NULL);
  g_strfreev (arr);
  gst_parse_context_free (ctx);
  g_error_free (err);
  err = NULL;
}

GST_END_TEST;

GST_START_TEST (test_preset)
{
  GstElement *element;
  GError *err = NULL;

  /* missing preset */
  element =
      gst_parse_launch
      ("fakesrc ! identity @preset=\"Wrong preset\" ! fakesink", &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_COULD_NOT_SET_PROPERTY);
  fail_unless (element != NULL, "Doesn't NULL return without FATAL_ERRORS");
  gst_clear_object (&element);
  g_clear_error (&err);
}

GST_END_TEST;

GST_START_TEST (test_flags)
{
  GstElement *element;
  GError *err = NULL;

  /* avoid misleading 'no such element' error debug messages when using cvs */
  if (!g_getenv ("GST_DEBUG"))
    gst_debug_set_default_threshold (GST_LEVEL_NONE);

  /* default behaviour is to return any already constructed bins/elements */
  element = gst_parse_launch_full ("fakesrc ! coffeesink", NULL, 0, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_NO_SUCH_ELEMENT);
  fail_unless (element != NULL, "expected partial pipeline/element");
  g_error_free (err);
  err = NULL;
  gst_object_unref (element);

  /* test GST_PARSE_FLAG_FATAL_ERRORS */
  element = gst_parse_launch_full ("fakesrc ! coffeesink", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_NO_SUCH_ELEMENT);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  g_error_free (err);
  err = NULL;

  /* test GST_PARSE_FLAG_FATAL_ERRORS without GError */
  element = gst_parse_launch_full ("fakesrc ! coffeesink", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS, NULL);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
}

GST_END_TEST;

GST_START_TEST (test_parsing)
{
  GstElement *pipeline;

  /* make sure we don't read beyond the end of the string */
  pipeline = gst_parse_launch_full ("filesrc location=x\\", NULL, 0, NULL);
  gst_object_unref (pipeline);
}

GST_END_TEST;

GST_START_TEST (test_untrusted_properties)
{
  GstParseContext *ctx;
  GstElement *element;
  GError *err = NULL;
  GstStructure *blocked, *report, *unresolved;
  gchar **refused_elements;
  const gchar *field;

  if (!g_getenv ("GST_DEBUG"))
    gst_debug_set_default_threshold (GST_LEVEL_NONE);

  /* filesink::location is marked GST_PARAM_UNTRUSTED_SENSITIVE. With the flag
   * set the parse must fail before the property is applied, and the blocked
   * assignment must be recorded in the context. */
  ctx = gst_parse_context_new ();
  element = gst_parse_launch_full ("fakesrc ! filesink location=/tmp/x", ctx,
      GST_PARSE_FLAG_FATAL_ERRORS | GST_PARSE_FLAG_NO_UNTRUSTED, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_SENSITIVE_PROPERTY);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  report = gst_parse_context_get_untrusted_report (ctx);
  fail_unless (report != NULL, "expected a report");
  fail_unless (gst_structure_has_name (report, "untrusted-content"));
  fail_unless (gst_structure_get (report, "properties", GST_TYPE_STRUCTURE,
          &blocked, NULL), "expected the refused properties");
  fail_unless (gst_structure_has_name (blocked,
          "untrusted-sensitive-properties"));
  fail_unless_equals_int (gst_structure_n_fields (blocked), 1);
  /* keyed by the unique instance name, auto-assigned here */
  field = gst_structure_nth_field_name (blocked, 0);
  fail_unless (g_str_has_prefix (field, "filesink"));
  fail_unless (g_str_has_suffix (field, ":location"));
  fail_unless_equals_string (gst_structure_get_string (blocked, field),
      "/tmp/x");
  gst_structure_free (blocked);
  gst_structure_free (report);
  gst_parse_context_free (ctx);
  g_clear_error (&err);

  /* An element that is not untrusted-aware is refused before it is created,
   * and every refusal is recorded, not only the one the error reports.
   * gst_parse_untrusted_report() unpacks the report without knowing its
   * layout. */
  ctx = gst_parse_context_new ();
  element = gst_parse_launch_full ("fdsrc ! filesink location=/tmp/x", ctx,
      GST_PARSE_FLAG_FATAL_ERRORS | GST_PARSE_FLAG_NO_UNTRUSTED, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_UNTRUSTED_ELEMENT);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  report = gst_parse_context_get_untrusted_report (ctx);
  fail_unless (report != NULL, "expected a report");
  fail_unless (gst_parse_untrusted_report (report, &refused_elements, &blocked,
          &unresolved), "expected an untrusted-content report");
  fail_unless (refused_elements != NULL, "expected the refused element listed");
  fail_unless_equals_int (g_strv_length (refused_elements), 1);
  fail_unless_equals_string (refused_elements[0], "fdsrc");
  /* the sensitive property of the other element is reported too */
  fail_unless (blocked != NULL, "expected the refused property");
  fail_unless_equals_int (gst_structure_n_fields (blocked), 1);
  /* no child failed to materialize here */
  fail_unless (unresolved == NULL, "did not expect unresolved properties");
  g_strfreev (refused_elements);
  gst_structure_free (blocked);
  gst_structure_free (report);
  gst_parse_context_free (ctx);
  g_clear_error (&err);

  /* gst_parse_untrusted_report() refuses a structure that is not a report and
   * leaves nothing to free. */
  {
    GstStructure *not_a_report = gst_structure_new_empty ("banana");

    blocked = unresolved = (GstStructure *) 0x1;
    refused_elements = (gchar **) 0x1;
    fail_if (gst_parse_untrusted_report (not_a_report, &refused_elements,
            &blocked, &unresolved));
    fail_unless (refused_elements == NULL);
    fail_unless (blocked == NULL);
    fail_unless (unresolved == NULL);
    gst_structure_free (not_a_report);
  }

  /* Without the flag the same pipeline parses fine. */
  element = gst_parse_launch_full ("fakesrc ! filesink location=/tmp/x", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err == NULL, "unexpected error: %s", err ? err->message : "");
  fail_unless (element != NULL, "expected a pipeline without the flag");
  gst_object_unref (element);

  /* A non-sensitive property is unaffected by the flag. */
  element = gst_parse_launch_full ("fakesrc num-buffers=1 ! fakesink", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS | GST_PARSE_FLAG_NO_UNTRUSTED, &err);
  fail_unless (err == NULL, "unexpected error: %s", err ? err->message : "");
  fail_unless (element != NULL,
      "expected non-sensitive property to be allowed");
  gst_object_unref (element);
}

GST_END_TEST;

/* Caps in a link specification are untrusted input: an invalid structure name
 * must be reported as a link error, not trip a precondition. */
GST_START_TEST (test_link_invalid_caps_name)
{
  GstElement *element;
  GError *err = NULL;

  if (!g_getenv ("GST_DEBUG"))
    gst_debug_set_default_threshold (GST_LEVEL_NONE);

  /* oss-fuzz 5202479235792896 */
  element = gst_parse_launch_full ("fakesrc ! 0/T ! fakesink", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_LINK);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  g_clear_error (&err);

  /* link-all takes the same caps parse */
  element = gst_parse_launch_full ("fakesrc : 0/T : fakesink", NULL,
      GST_PARSE_FLAG_FATAL_ERRORS, &err);
  fail_unless (err != NULL, "expected error");
  fail_unless_equals_int (err->code, GST_PARSE_ERROR_LINK);
  fail_unless (element == NULL, "expected NULL return with FATAL_ERRORS");
  g_clear_error (&err);
}

GST_END_TEST;

static Suite *
parse_suite (void)
{
  Suite *s = suite_create ("Parse Launch syntax");
  TCase *tc_chain = tcase_create ("parselaunch");

  /* time out after 20s, not the default 3 */
  tcase_set_timeout (tc_chain, 20);

  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_launch_lines);
  tcase_add_test (tc_chain, test_launch_lines2);
  tcase_add_test (tc_chain, expected_to_fail_pipes);
  tcase_add_test (tc_chain, leaking_fail_pipes);
  tcase_add_test (tc_chain, delayed_link);
  tcase_add_test (tc_chain, test_bin_no_auto_ghostpads);
  tcase_add_test (tc_chain, test_bin_no_auto_ghostpads_parse_bin);
  tcase_add_test (tc_chain, test_property_range);
  tcase_add_test (tc_chain, test_flags);
  tcase_add_test (tc_chain, test_missing_elements);
  tcase_add_test (tc_chain, test_parsing);
  tcase_add_test (tc_chain, test_untrusted_properties);
  tcase_add_test (tc_chain, test_preset);
  tcase_add_test (tc_chain, test_link_invalid_caps_name);
  return s;
}

GST_CHECK_MAIN (parse);

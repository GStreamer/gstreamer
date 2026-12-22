/* GStreamer
 * Copyright (C) 2005 Andy Wingo <wingo@pobox.com>
 * Copyright (C) <2005> Thomas Vander Stichele <thomas at apestaart dot org>
 *
 * gstcaps.c: Unit test for GstCaps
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
#include <gst/gstcaps.h>
#include "capslist.h"

GST_START_TEST (test_from_string)
{
  GstCaps *caps;
  GstCaps *caps2;
  gchar *to_str;
  int i;

  for (i = 0; i < G_N_ELEMENTS (caps_list); i++) {
    caps = gst_caps_from_string (caps_list[i]);
    fail_if (caps == NULL,
        "Could not create caps from string %s\n", caps_list[i]);
    to_str = gst_caps_to_string (caps);
    fail_if (to_str == NULL,
        "Could not convert caps back to string %s\n", caps_list[i]);
    caps2 = gst_caps_from_string (to_str);
    fail_if (caps2 == NULL, "Could not create caps from string %s\n", to_str);
    g_free (to_str);

    fail_unless (gst_caps_is_equal (caps, caps));
    fail_unless (gst_caps_is_equal (caps, caps2));
    gst_caps_unref (caps2);

    to_str = gst_caps_serialize (caps, GST_SERIALIZE_FLAG_NONE);
    fail_if (to_str == NULL,
        "Could not convert caps back to string %s\n", caps_list[i]);
    caps2 = gst_caps_from_string (to_str);
    fail_unless (gst_caps_is_equal (caps, caps));
    fail_unless (gst_caps_is_equal (caps, caps2));

    gst_caps_unref (caps);
    gst_caps_unref (caps2);
    g_free (to_str);
  }
}

GST_END_TEST;

/* Structure names in caps strings come from untrusted input, so they must be
 * rejected as a parse error instead of tripping the precondition of
 * gst_structure_new_empty(). */
GST_START_TEST (test_from_string_invalid_structure_name)
{
  static const gchar *const invalid[] = {
    "\"\"",                     /* quoted empty name (oss-fuzz 5202479235792896) */
    "0/T",                      /* starts with a digit (oss-fuzz 5202479235792896) */
    "62++LT2++LT",              /* starts with a digit (oss-fuzz 5250994917933056) */
    "a&b",                      /* invalid character */
    "a b",                      /* space ends the name, not a valid name */
    "\"a b\"",                  /* quoted name with a space */
    "1",                        /* single invalid character */
  };
  static const gchar *const valid[] = {
    "a",                        /* shortest valid name */
    "A",                        /* single uppercase letter */
    "a1",                       /* digit after the first character */
    "a-b.c:d*e+f/g",            /* all accepted punctuation */
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (invalid); i++) {
    GstCaps *caps = gst_caps_from_string (invalid[i]);
    fail_unless (caps == NULL, "caps from invalid name \"%s\" must not parse",
        invalid[i]);
  }

  for (i = 0; i < G_N_ELEMENTS (valid); i++) {
    GstCaps *caps = gst_caps_from_string (valid[i]);
    fail_unless (caps != NULL, "caps from valid name \"%s\" must parse",
        valid[i]);
    gst_caps_unref (caps);
  }
}

GST_END_TEST;

GST_START_TEST (test_double_append)
{
  GstStructure *s1;
  GstCaps *c1;

  c1 = gst_caps_new_empty ();
  s1 = gst_structure_from_string ("audio/x-raw,rate=44100", NULL);
  gst_caps_append_structure (c1, s1);
  ASSERT_CRITICAL (gst_caps_append_structure (c1, s1));

  gst_caps_unref (c1);
}

GST_END_TEST;

GST_START_TEST (test_mutability)
{
  GstStructure *s1;
  GstCaps *c1;
  gint ret;

  c1 = gst_caps_new_empty ();
  s1 = gst_structure_from_string ("audio/x-raw,rate=44100", NULL);
  gst_structure_set (s1, "rate", G_TYPE_INT, 48000, NULL);
  gst_caps_append_structure (c1, s1);
  gst_structure_set (s1, "rate", G_TYPE_INT, 22500, NULL);
  gst_caps_ref (c1);
  ASSERT_CRITICAL (gst_structure_set (s1, "rate", G_TYPE_INT, 11250, NULL));
  fail_unless (gst_structure_get_int (s1, "rate", &ret));
  fail_unless (ret == 22500);
  ASSERT_CRITICAL (gst_caps_set_simple (c1, "rate", G_TYPE_INT, 11250, NULL));
  fail_unless (gst_structure_get_int (s1, "rate", &ret));
  fail_unless (ret == 22500);
  gst_caps_unref (c1);
  gst_structure_set (s1, "rate", G_TYPE_INT, 11250, NULL);
  fail_unless (gst_structure_get_int (s1, "rate", &ret));
  fail_unless (ret == 11250);
  gst_caps_set_simple (c1, "rate", G_TYPE_INT, 1, NULL);
  fail_unless (gst_structure_get_int (s1, "rate", &ret));
  fail_unless (ret == 1);
  gst_caps_unref (c1);
}

GST_END_TEST;

GST_START_TEST (test_static_caps)
{
  static GstStaticCaps scaps = GST_STATIC_CAPS ("audio/x-raw,rate=44100");
  GstCaps *caps1;
  GstCaps *caps2;
  static GstStaticCaps sany = GST_STATIC_CAPS_ANY;
  static GstStaticCaps snone = GST_STATIC_CAPS_NONE;

  /* caps creation */
  caps1 = gst_static_caps_get (&scaps);
  fail_unless (caps1 != NULL);
  /* 1 refcount core, one from us */
  fail_unless (GST_CAPS_REFCOUNT (caps1) == 2);

  /* caps should be the same */
  caps2 = gst_static_caps_get (&scaps);
  fail_unless (caps2 != NULL);
  /* 1 refcount core, two from us */
  fail_unless (GST_CAPS_REFCOUNT (caps1) == 3);
  /* caps must be equal */
  fail_unless (caps1 == caps2);

  gst_caps_unref (caps1);
  gst_caps_unref (caps2);

  caps1 = gst_static_caps_get (&sany);
  fail_unless (gst_caps_is_equal (caps1, GST_CAPS_ANY));
  caps2 = gst_static_caps_get (&snone);
  fail_unless (gst_caps_is_equal (caps2, GST_CAPS_NONE));
  fail_if (gst_caps_is_equal (caps1, caps2));
  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
}

GST_END_TEST;

GST_START_TEST (test_static_caps_nested_may_be_leaked)
{
  /* *INDENT-OFF* */
  static GstStaticCaps scaps = GST_STATIC_CAPS (
      "video/x-raw,"
        "tensors=(structure)["
          "tensorgroups,"
            "out=(/uniquelist){"
              "(GstCaps)["
                "tensor/strided,"
                  "tensor-id=(string)out,"
                  "type=(string)float32"
              "]"
            "}"
        "]");
  /* *INDENT-ON* */
  GstCaps *caps;
  const GValue *tensors, *uniquelist, *nested;

  caps = gst_static_caps_get (&scaps);
  fail_unless (caps != NULL);
  fail_unless (GST_MINI_OBJECT_FLAG_IS_SET (caps,
          GST_MINI_OBJECT_FLAG_MAY_BE_LEAKED));

  /* Descend tensors -> tensorgroups -> out (uniquelist) -> (GstCaps) */
  tensors = gst_structure_get_value (gst_caps_get_structure (caps, 0),
      "tensors");
  fail_unless (tensors != NULL && GST_VALUE_HOLDS_STRUCTURE (tensors));

  uniquelist = gst_structure_get_value (gst_value_get_structure (tensors),
      "out");
  fail_unless (uniquelist != NULL && GST_VALUE_HOLDS_UNIQUE_LIST (uniquelist));
  fail_unless (gst_value_unique_list_get_size (uniquelist) == 1);

  nested = gst_value_unique_list_get_value (uniquelist, 0);
  fail_unless (nested != NULL && GST_VALUE_HOLDS_CAPS (nested));
  fail_unless (GST_MINI_OBJECT_FLAG_IS_SET (gst_value_get_caps (nested),
          GST_MINI_OBJECT_FLAG_MAY_BE_LEAKED));

  gst_caps_unref (caps);
}

GST_END_TEST;

static const gchar non_simple_caps_string[] =
    "video/x-raw, format=(string)I420, framerate=(fraction)[ 1/100, 100 ], "
    "width=(int)[ 16, 4096 ], height=(int)[ 16, 4096 ]; video/x-raw, "
    "format=(string)YUY2, framerate=(fraction)[ 1/100, 100 ], width=(int)[ 16, 4096 ], "
    "height=(int)[ 16, 4096 ]; video/x-raw, format=(string)RGB8_PALETTED, "
    "framerate=(fraction)[ 1/100, 100 ], width=(int)[ 16, 4096 ], "
    "height=(int)[ 16, 4096 ]; video/x-raw, "
    "format=(string){ I420, YUY2, YV12 }, width=(int)[ 16, 4096 ], "
    "height=(int)[ 16, 4096 ], framerate=(fraction)[ 1/100, 100 ]";

static gboolean
check_string_list (const GValue * format_value)
{
  const GValue *string_value;
  gboolean got_rgb8 = FALSE;
  gboolean got_yv12 = FALSE;
  gboolean got_i420 = FALSE;
  gboolean got_yuy2 = FALSE;
  const gchar *string;

  string_value = gst_value_list_get_value (format_value, 0);
  fail_unless (string_value != NULL);
  fail_unless (G_VALUE_HOLDS_STRING (string_value));
  string = g_value_get_string (string_value);
  fail_unless (string != NULL);
  got_rgb8 = got_rgb8 || (g_str_equal (string, "RGB8_PALETTED"));
  got_i420 = got_i420 || (g_str_equal (string, "I420"));
  got_yuy2 = got_yuy2 || (g_str_equal (string, "YUY2"));
  got_yv12 = got_yv12 || (g_str_equal (string, "YV12"));

  string_value = gst_value_list_get_value (format_value, 1);
  fail_unless (string_value != NULL);
  fail_unless (G_VALUE_HOLDS_STRING (string_value));
  string = g_value_get_string (string_value);
  fail_unless (string != NULL);
  got_rgb8 = got_rgb8 || (g_str_equal (string, "RGB8_PALETTED"));
  got_i420 = got_i420 || (g_str_equal (string, "I420"));
  got_yuy2 = got_yuy2 || (g_str_equal (string, "YUY2"));
  got_yv12 = got_yv12 || (g_str_equal (string, "YV12"));

  string_value = gst_value_list_get_value (format_value, 2);
  fail_unless (string_value != NULL);
  fail_unless (G_VALUE_HOLDS_STRING (string_value));
  string = g_value_get_string (string_value);
  fail_unless (string != NULL);
  got_rgb8 = got_rgb8 || (g_str_equal (string, "RGB8_PALETTED"));
  got_i420 = got_i420 || (g_str_equal (string, "I420"));
  got_yuy2 = got_yuy2 || (g_str_equal (string, "YUY2"));
  got_yv12 = got_yv12 || (g_str_equal (string, "YV12"));

  string_value = gst_value_list_get_value (format_value, 3);
  fail_unless (string_value != NULL);
  fail_unless (G_VALUE_HOLDS_STRING (string_value));
  string = g_value_get_string (string_value);
  fail_unless (string != NULL);
  got_rgb8 = got_rgb8 || (g_str_equal (string, "RGB8_PALETTED"));
  got_i420 = got_i420 || (g_str_equal (string, "I420"));
  got_yuy2 = got_yuy2 || (g_str_equal (string, "YUY2"));
  got_yv12 = got_yv12 || (g_str_equal (string, "YV12"));

  return (got_rgb8 && got_i420 && got_yuy2 && got_yv12);
}

GST_START_TEST (test_simplify)
{
  GstStructure *s1;
  GstCaps *caps;

  caps = gst_caps_from_string (non_simple_caps_string);
  fail_unless (caps != NULL,
      "gst_caps_from_string (non_simple_caps_string) failed");

  caps = gst_caps_simplify (caps);
  fail_unless (caps != NULL, "gst_caps_simplify() should have worked");

  /* check simplified caps, should be:
   *
   * video/x-raw, format=(string){ RGB8_PALETTED, YV12, YUY2, I420 },
   *     width=(int)[ 16, 4096 ], height=(int)[ 16, 4096 ],
   *     framerate=(fraction)[ 1/100, 100 ]
   */
  GST_DEBUG ("simplyfied %" GST_PTR_FORMAT, caps);
  fail_unless (gst_caps_get_size (caps) == 1);
  s1 = gst_caps_get_structure (caps, 0);
  fail_unless (s1 != NULL);

  fail_unless (gst_structure_has_name (s1, "video/x-raw"));
  {
    const GValue *framerate_value;
    const GValue *format_value;
    const GValue *width_value;
    const GValue *height_value;
    const GValue *val_fps;
    GValue test_fps = { 0, };
    gint min_width, max_width;
    gint min_height, max_height;

    format_value = gst_structure_get_value (s1, "format");
    fail_unless (format_value != NULL);
    fail_unless (GST_VALUE_HOLDS_LIST (format_value));
    fail_unless (gst_value_list_get_size (format_value) == 4);
    fail_unless (check_string_list (format_value) == TRUE);

    g_value_init (&test_fps, GST_TYPE_FRACTION);
    framerate_value = gst_structure_get_value (s1, "framerate");
    fail_unless (framerate_value != NULL);
    fail_unless (GST_VALUE_HOLDS_FRACTION_RANGE (framerate_value));

    val_fps = gst_value_get_fraction_range_min (framerate_value);
    gst_value_set_fraction (&test_fps, 1, 100);
    fail_unless (gst_value_compare (&test_fps, val_fps) == GST_VALUE_EQUAL);

    val_fps = gst_value_get_fraction_range_max (framerate_value);
    gst_value_set_fraction (&test_fps, 100, 1);
    fail_unless (gst_value_compare (&test_fps, val_fps) == GST_VALUE_EQUAL);

    g_value_unset (&test_fps);

    width_value = gst_structure_get_value (s1, "width");
    fail_unless (width_value != NULL);
    fail_unless (GST_VALUE_HOLDS_INT_RANGE (width_value));
    min_width = gst_value_get_int_range_min (width_value);
    max_width = gst_value_get_int_range_max (width_value);
    fail_unless (min_width == 16 && max_width == 4096);

    height_value = gst_structure_get_value (s1, "height");
    fail_unless (height_value != NULL);
    fail_unless (GST_VALUE_HOLDS_INT_RANGE (height_value));
    min_height = gst_value_get_int_range_min (height_value);
    max_height = gst_value_get_int_range_max (height_value);
    fail_unless (min_height == 16 && max_height == 4096);
  }

  gst_caps_unref (caps);

  caps = gst_caps_new_empty ();
  caps = gst_caps_simplify (caps);
  fail_unless (gst_caps_is_empty (caps));
  gst_caps_unref (caps);

  caps = gst_caps_new_any ();
  caps = gst_caps_simplify (caps);
  fail_unless (gst_caps_is_any (caps));
  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_truncate)
{
  GstCaps *caps;

  caps = gst_caps_from_string (non_simple_caps_string);
  fail_unless (caps != NULL,
      "gst_caps_from_string (non_simple_caps_string) failed");
  fail_unless_equals_int (gst_caps_get_size (caps), 4);
  caps = gst_caps_truncate (caps);
  fail_unless_equals_int (gst_caps_get_size (caps), 1);
  gst_caps_unref (caps);

  caps = gst_caps_new_empty ();
  caps = gst_caps_truncate (caps);
  fail_if (caps == NULL);
  fail_unless (gst_caps_is_empty (caps));
  gst_caps_unref (caps);

  caps = gst_caps_new_any ();
  caps = gst_caps_truncate (caps);
  fail_if (caps == NULL);
  fail_unless (gst_caps_is_any (caps));
  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_fixate)
{
  GstCaps *caps, *expected;

  caps = gst_caps_from_string (non_simple_caps_string);
  fail_unless (caps != NULL,
      "gst_caps_from_string (non_simple_caps_string) failed");
  fail_unless_equals_int (gst_caps_get_size (caps), 4);
  caps = gst_caps_fixate (caps);
  fail_unless_equals_int (gst_caps_get_size (caps), 1);
  expected =
      gst_caps_from_string
      ("video/x-raw, format=(string)I420, framerate=(fraction)1/100, "
      "width=(int)16, height=(int)16");
  fail_unless (gst_caps_is_equal (caps, expected));
  gst_caps_unref (caps);
  gst_caps_unref (expected);

  caps = gst_caps_new_empty ();
  caps = gst_caps_fixate (caps);
  fail_if (caps == NULL);
  fail_unless (gst_caps_is_empty (caps));
  gst_caps_unref (caps);

  caps =
      gst_caps_from_string
      ("video/x-raw, tensor = (GstCaps)[tensor/strided, dims=<0, [5, MAX]>]");
  caps = gst_caps_fixate (caps);
  expected =
      gst_caps_from_string
      ("video/x-raw, tensor = (GstCaps)[tensor/strided, dims=<0, 5>]");

  fail_unless (gst_caps_is_equal (caps, expected));
  gst_caps_unref (caps);
  gst_caps_unref (expected);

}

GST_END_TEST;

GST_START_TEST (test_subset)
{
  GstCaps *c1, *c2;

  c1 = gst_caps_from_string ("video/x-raw; video/x-raw");
  c2 = gst_caps_from_string ("video/x-raw, format=(string)YUY2");
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_if (gst_caps_is_subset (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string
      ("audio/x-raw, channels=(int)[ 1, 2 ], rate=(int)44100");
  c2 = gst_caps_from_string ("audio/x-raw, channels=(int)1, rate=(int)44100");
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_if (gst_caps_is_subset (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("audio/x-raw, channels=(int) {1}");
  c2 = gst_caps_from_string ("audio/x-raw, channels=(int)1");
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_equal (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string
      ("audio/x-raw, rate=(int)44100, channels=(int)3, format=(string)U16_LE");
  c2 = gst_caps_from_string
      ("audio/x-raw, rate=(int)[ 1, 2147483647 ], channels=(int)[ 1, 2147483647 ], format=(string){ S16_LE, U16_LE }");
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_subset (c2, c1));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-h264, parsed=(boolean)true");
  c2 = gst_caps_from_string
      ("video/x-h264, stream-format=(string)byte-stream, alignment=(string)nal");
  fail_if (gst_caps_is_subset (c2, c1));
  fail_if (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_equal (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-h264, parsed=(boolean)true");
  c2 = gst_caps_new_empty ();
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_if (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_equal (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-h264, parsed=(boolean)true");
  c2 = gst_caps_new_any ();
  fail_if (gst_caps_is_subset (c2, c1));
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_equal (c1, c2));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("tensor/strided, dims=<(int)1, (int)11>");
  c2 = gst_caps_from_string ("tensor/strided, dims=<(int)[0,1], (int)[10,15]>");
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_subset (c2, c1));
  gst_caps_unref (c1);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("tensor/strided, dims=<(int)1, (int)11>");
  c2 = gst_caps_from_string ("tensor/strided, dims=<(int)1, (int)[10,15]>");
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_subset (c2, c1));
  gst_caps_unref (c1);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_subset_duplication)
{
  GstCaps *c1, *c2;

  c1 = gst_caps_from_string ("audio/x-raw, format=(string)F32LE");
  c2 = gst_caps_from_string ("audio/x-raw, format=(string)F32LE");

  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));

  gst_caps_unref (c2);
  c2 = gst_caps_from_string ("audio/x-raw, format=(string){ F32LE }");

  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));

  gst_caps_unref (c2);
  c2 = gst_caps_from_string ("audio/x-raw, format=(string){ F32LE, F32LE }");

  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));

  gst_caps_unref (c2);
  c2 = gst_caps_from_string
      ("audio/x-raw, format=(string){ F32LE, F32LE, F32LE }");

  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));

  gst_caps_unref (c1);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_merge_fundamental)
{
  GstCaps *c1, *c2;

  /* ANY + specific = ANY */
  c1 = gst_caps_from_string ("audio/x-raw,rate=44100");
  c2 = gst_caps_new_any ();
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 0, NULL);
  fail_unless (gst_caps_is_any (c2), NULL);
  gst_caps_unref (c2);

  /* specific + ANY = ANY */
  c2 = gst_caps_from_string ("audio/x-raw,rate=44100");
  c1 = gst_caps_new_any ();
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 0, NULL);
  fail_unless (gst_caps_is_any (c2), NULL);
  gst_caps_unref (c2);

  /* EMPTY + specific = specific */
  c1 = gst_caps_from_string ("audio/x-raw,rate=44100");
  c2 = gst_caps_new_empty ();
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  fail_if (gst_caps_is_empty (c2), NULL);
  gst_caps_unref (c2);

  /* specific + EMPTY = specific */
  c2 = gst_caps_from_string ("audio/x-raw,rate=44100");
  c1 = gst_caps_new_empty ();
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  fail_if (gst_caps_is_empty (c2), NULL);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_merge_same)
{
  GstCaps *c1, *c2, *test;

  /* this is the same */
  c1 = gst_caps_from_string ("audio/x-raw,rate=44100,channels=1");
  c2 = gst_caps_from_string ("audio/x-raw,rate=44100,channels=1");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,rate=44100,channels=1");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (test);
  gst_caps_unref (c2);

  /* and so is this */
  c1 = gst_caps_from_string ("audio/x-raw,rate=44100,channels=1");
  c2 = gst_caps_from_string ("audio/x-raw,channels=1,rate=44100");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-foo, data=(buffer)AA");
  c2 = gst_caps_from_string ("video/x-foo, data=(buffer)AABB");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-foo, data=(buffer)AABB");
  c2 = gst_caps_from_string ("video/x-foo, data=(buffer)AA");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-foo, data=(buffer)AA");
  c2 = gst_caps_from_string ("video/x-foo, data=(buffer)AA");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  gst_caps_unref (c2);

  c1 = gst_caps_from_string ("video/x-foo, data=(buffer)AA");
  c2 = gst_caps_from_string ("video/x-bar, data=(buffer)AA");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_merge_subset)
{
  GstCaps *c1, *c2, *test;

  /* the 2nd is already covered */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,2]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=1");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,2]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* here it is not */
  c2 = gst_caps_from_string ("audio/x-raw,channels=1,rate=44100");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[1,2],rate=44100");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,2],rate=44100");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* second one was already contained in the first one */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,3]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[1,2]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,3]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* second one was already contained in the first one */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[1,2]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* second one was already contained in the first one */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[2,4]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* second one was already contained in the first one */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[2,3]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* these caps cannot be merged */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[2,3]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[1,4]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test =
      gst_caps_from_string
      ("audio/x-raw,channels=[2,3];audio/x-raw,channels=[1,4]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* these caps cannot be merged */
  c2 = gst_caps_from_string ("audio/x-raw,channels=[1,2]");
  c1 = gst_caps_from_string ("audio/x-raw,channels=[1,3]");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test =
      gst_caps_from_string
      ("audio/x-raw,channels=[1,2];audio/x-raw,channels=[1,3]");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  c2 = gst_caps_from_string ("audio/x-raw,channels={1,2}");
  c1 = gst_caps_from_string ("audio/x-raw,channels={1,2,3,4}");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels={1,2};"
      "audio/x-raw,channels={1,2,3,4}");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  c2 = gst_caps_from_string ("audio/x-raw,channels={1,2}");
  c1 = gst_caps_from_string ("audio/x-raw,channels={1,3}");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels={1,2};"
      "audio/x-raw,channels={1,3}");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  c2 = gst_caps_from_string ("video/x-raw, framerate=(fraction){ 15/2, 5/1 }");
  c1 = gst_caps_from_string ("video/x-raw, framerate=(fraction){ 15/1, 5/1 }");
  test = gst_caps_copy (c1);
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_is_subset (test, c2));
  gst_caps_unref (test);
  gst_caps_unref (c2);

  c2 = gst_caps_from_string ("audio/x-raw");
  c1 = gst_caps_from_string ("audio/x-raw,channels=1");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 1, NULL);
  test = gst_caps_from_string ("audio/x-raw");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);

  c2 = gst_caps_from_string ("audio/x-raw,channels=1");
  c1 = gst_caps_from_string ("audio/x-raw");
  c2 = gst_caps_merge (c2, c1);
  GST_DEBUG ("merged: (%d) %" GST_PTR_FORMAT, gst_caps_get_size (c2), c2);
  fail_unless (gst_caps_get_size (c2) == 2, NULL);
  test = gst_caps_from_string ("audio/x-raw,channels=1; audio/x-raw");
  fail_unless (gst_caps_is_equal (c2, test));
  gst_caps_unref (c2);
  gst_caps_unref (test);
}

GST_END_TEST;

GST_START_TEST (test_intersect)
{
  GstStructure *s;
  GstCaps *c1, *c2, *ci1, *ci2;

  /* field not specified = any value possible, so the intersection
   * should keep fields which are only part of one set of caps */
  c2 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c1 = gst_caps_from_string ("video/x-raw,format=(string)I420");

  ci1 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);
  fail_unless (gst_caps_get_size (ci1) == 1, NULL);
  s = gst_caps_get_structure (ci1, 0);
  fail_unless (gst_structure_has_name (s, "video/x-raw"));
  fail_unless (gst_structure_get_value (s, "format") != NULL);
  fail_unless (gst_structure_get_value (s, "width") != NULL);

  /* with changed order */
  ci2 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);
  fail_unless (gst_caps_get_size (ci2) == 1, NULL);
  s = gst_caps_get_structure (ci2, 0);
  fail_unless (gst_structure_has_name (s, "video/x-raw"));
  fail_unless (gst_structure_get_value (s, "format") != NULL);
  fail_unless (gst_structure_get_value (s, "width") != NULL);

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);

  /* ========== */

  c2 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c1 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=30");

  ci1 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);
  fail_unless (gst_caps_is_empty (ci1), NULL);

  /* with changed order */
  ci2 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);
  fail_unless (gst_caps_is_empty (ci2), NULL);

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);

  /* ========== */

  c2 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c1 = gst_caps_from_string ("video/x-raw2,format=(string)I420,width=20");

  ci1 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);
  fail_unless (gst_caps_is_empty (ci1), NULL);

  /* with changed order */
  ci2 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);
  fail_unless (gst_caps_is_empty (ci2), NULL);

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);

  /* ========== */

  c2 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c1 = gst_caps_from_string ("video/x-raw,format=(string)I420,height=30");

  ci1 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);
  fail_unless (gst_caps_get_size (ci1) == 1, NULL);
  s = gst_caps_get_structure (ci1, 0);
  fail_unless (gst_structure_has_name (s, "video/x-raw"));
  fail_unless (gst_structure_get_value (s, "format") != NULL);
  fail_unless (gst_structure_get_value (s, "width") != NULL);
  fail_unless (gst_structure_get_value (s, "height") != NULL);

  /* with changed order */
  ci2 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);
  fail_unless (gst_caps_get_size (ci2) == 1, NULL);
  s = gst_caps_get_structure (ci2, 0);
  fail_unless (gst_structure_has_name (s, "video/x-raw"));
  fail_unless (gst_structure_get_value (s, "format") != NULL);
  fail_unless (gst_structure_get_value (s, "height") != NULL);
  fail_unless (gst_structure_get_value (s, "width") != NULL);

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);

  /* ========== */

  c1 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c2 = gst_caps_new_empty ();

  ci1 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);

  fail_unless (gst_caps_is_empty (ci1));
  fail_unless (gst_caps_get_size (ci1) == 0);

  ci2 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);

  fail_unless (gst_caps_is_empty (ci2));
  fail_unless (gst_caps_get_size (ci2) == 0);

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);


  /* ========== */

  c1 = gst_caps_from_string ("video/x-raw,format=(string)I420,width=20");
  c2 = gst_caps_new_any ();

  ci1 = gst_caps_intersect (c1, c2);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci1);

  fail_unless (gst_caps_is_equal (ci1, c1));

  ci2 = gst_caps_intersect (c2, c1);
  GST_DEBUG ("intersected: %" GST_PTR_FORMAT, ci2);

  fail_unless (gst_caps_is_equal (ci2, c1));

  fail_unless (gst_caps_is_equal (ci1, ci2));

  gst_caps_unref (ci1);
  gst_caps_unref (ci2);

  gst_caps_unref (c1);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_intersect2)
{
  GstCaps *caps1, *caps2, *icaps;

  /* tests array subtraction */
  caps1 = gst_caps_from_string ("audio/x-raw, "
      "channel-positions=(int)<                      "
      "{ 1, 2, 3, 4, 5, 6 },                         "
      "{ 1, 2, 3, 4, 5, 6 },                         "
      "{ 1, 2, 3, 4, 5, 6 },                         "
      "{ 1, 2, 3, 4, 5, 6 },                         "
      "{ 1, 2, 3, 4, 5, 6 },                         " "{ 1, 2, 3, 4, 5, 6 }>");
  caps2 = gst_caps_from_string ("audio/x-raw, "
      "channel-positions=(int)< 1, 2, 3, 4, 5, 6 >");
  icaps = gst_caps_intersect (caps1, caps2);
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, caps2));
  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (icaps);

  /* ===== */

  caps1 = gst_caps_from_string ("some/type, foo=(int)< { 1, 2 }, { 3, 4} >");
  caps2 = gst_caps_from_string ("some/type, foo=(int)< 1, 3 >");
  icaps = gst_caps_intersect (caps1, caps2);
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, caps2));
  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (icaps);
}

GST_END_TEST;

GST_START_TEST (test_intersect_list_duplicate)
{
  GstCaps *caps1, *caps2, *icaps;

  /* make sure we don't take too long to intersect these.. */
  caps1 = gst_caps_from_string ("video/x-raw, format=(string)YV12; "
      "video/x-raw, format=(string)I420; video/x-raw, format=(string)YUY2; "
      "video/x-raw, format=(string)UYVY; "
      "video/x-raw, format=(string){ I420, YV12, YUY2, UYVY, AYUV, RGBx, BGRx,"
      " xRGB, xBGR, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } } } } }, BGRA, ARGB, { ABGR, ABGR, "
      "{ ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } } } } }, "
      "RGB, BGR, Y41B, Y42B, YVYU, Y444 }; "
      "video/x-raw, format=(string){ I420, YV12, YUY2, UYVY, AYUV, RGBx, BGRx, "
      "xRGB, xBGR, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } } } } }, BGRA, ARGB, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } } } } }, "
      "RGB, BGR, Y41B, Y42B, YVYU, Y444, NV12, NV21 }; "
      "video/x-raw, format=(string){ I420, YV12, YUY2, UYVY, AYUV, RGBx, "
      "BGRx, xRGB, xBGR, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } }, { RGBA, RGBA, { RGBA, RGBA }, "
      "{ RGBA, RGBA, { RGBA, RGBA } } } }, BGRA, ARGB, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } }, "
      "{ ABGR, ABGR, { ABGR, ABGR }, { ABGR, ABGR, { ABGR, ABGR } } } }, "
      "RGB, BGR, Y41B, Y42B, YVYU, Y444, NV12, NV21 }");

  caps2 = gst_caps_copy (caps1);

  icaps = gst_caps_intersect (caps1, caps2);

  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (icaps);
}

GST_END_TEST;

GST_START_TEST (test_intersect_zigzag)
{
  GstCaps *caps1, *caps2, *icaps, *result;

  /* tests if caps order is maintained */
  caps1 = gst_caps_from_string ("format/A; format/B; format/C; format/D");
  caps2 = gst_caps_from_string ("format/D; format/A; format/B; format/C");

  icaps = gst_caps_intersect_full (caps1, caps2, GST_CAPS_INTERSECT_ZIG_ZAG);
  result = gst_caps_from_string ("format/B; format/A; format/D; format/C");
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, result));
  gst_caps_unref (icaps);
  gst_caps_unref (result);

  icaps = gst_caps_intersect_full (caps2, caps1, GST_CAPS_INTERSECT_FIRST);
  result = gst_caps_from_string ("format/A; format/B; format/D; format/C");
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, result));
  gst_caps_unref (icaps);
  gst_caps_unref (result);

  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
}

GST_END_TEST;


GST_START_TEST (test_intersect_first)
{
  GstCaps *caps1, *caps2, *icaps, *result;

  /* tests if caps order is maintained */
  caps1 = gst_caps_from_string ("format/A; format/B; format/C; format/D");
  caps2 = gst_caps_from_string ("format/C; format/D; format/A");
  icaps = gst_caps_intersect_full (caps1, caps2, GST_CAPS_INTERSECT_FIRST);
  result = gst_caps_from_string ("format/A; format/C; format/D");
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, result));
  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (icaps);
  gst_caps_unref (result);
}

GST_END_TEST;


GST_START_TEST (test_intersect_first2)
{
  GstCaps *caps1, *caps2, *icaps, *result;

  /* tests if caps order is maintained */
  caps1 = gst_caps_from_string ("format/A; format/B; format/C; format/D");
  caps2 = gst_caps_from_string ("format/D; format/A; format/B; format/C");

  icaps = gst_caps_intersect_full (caps1, caps2, GST_CAPS_INTERSECT_FIRST);
  result = gst_caps_from_string ("format/A; format/B; format/C; format/D");
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, result));
  gst_caps_unref (icaps);
  gst_caps_unref (result);

  icaps = gst_caps_intersect_full (caps2, caps1, GST_CAPS_INTERSECT_FIRST);
  result = gst_caps_from_string ("format/D; format/A; format/B; format/C");
  GST_LOG ("intersected caps: %" GST_PTR_FORMAT, icaps);
  fail_if (gst_caps_is_empty (icaps));
  fail_unless (gst_caps_is_equal (icaps, result));
  gst_caps_unref (icaps);
  gst_caps_unref (result);

  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
}

GST_END_TEST;

GST_START_TEST (test_intersect_duplication)
{
  GstCaps *c1, *c2, *test;

  c1 = gst_caps_from_string
      ("audio/x-raw, format=(string)S16_LE, rate=(int)[ 1, 2147483647 ], channels=(int)[ 1, 2 ]");
  c2 = gst_caps_from_string
      ("audio/x-raw, format=(string) { S16_LE, S16_BE, U16_LE, U16_BE }, rate=(int)[ 1, 2147483647 ], channels=(int)[ 1, 2 ]; audio/x-raw, format=(string) { S16_LE, S16_BE, U16_LE, U16_BE }, rate=(int)[ 1, 2147483647 ], channels=(int)[ 1, 11 ]; audio/x-raw, format=(string) { S16_LE, S16_BE, U16_LE, U16_BE }, rate=(int)[ 1, 2147483647 ], channels=(int)[ 1, 11 ]");

  test = gst_caps_intersect_full (c1, c2, GST_CAPS_INTERSECT_FIRST);
  fail_unless_equals_int (gst_caps_get_size (test), 1);
  fail_unless (gst_caps_is_equal (c1, test));
  gst_caps_unref (c1);
  gst_caps_unref (c2);
  gst_caps_unref (test);
}

GST_END_TEST;

GST_START_TEST (test_intersect_flagset)
{
  GstCaps *c1, *c2, *test;
  GType test_flagset_type;
  GstSeekFlags test_flags, test_mask;
  gchar *test_string;

  /* Test that matching bits inside the mask intersect,
   * and bits outside the mask don't matter */
  c1 = gst_caps_from_string ("test/x-caps,field=ffd81d:fffff0");
  c2 = gst_caps_from_string ("test/x-caps,field=0fd81f:0ffff0");

  test = gst_caps_intersect_full (c1, c2, GST_CAPS_INTERSECT_FIRST);
  fail_unless_equals_int (gst_caps_get_size (test), 1);
  fail_unless (gst_caps_is_equal (c1, test));
  gst_caps_unref (c1);
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* Test that non-matching bits in the mask don't intersect */
  c1 = gst_caps_from_string ("test/x-caps,field=ff001d:0ffff0");
  c2 = gst_caps_from_string ("test/x-caps,field=0fd81f:0ffff0");

  test = gst_caps_intersect_full (c1, c2, GST_CAPS_INTERSECT_FIRST);
  fail_unless (gst_caps_is_empty (test));
  gst_caps_unref (c1);
  gst_caps_unref (c2);
  gst_caps_unref (test);

  /* Check custom flags type serialisation and de-serialisation */
  test_flagset_type = gst_flagset_register (GST_TYPE_SEEK_FLAGS);
  fail_unless (g_type_is_a (test_flagset_type, GST_TYPE_FLAG_SET));

  test_flags =
      GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE |
      GST_SEEK_FLAG_TRICKMODE_KEY_UNITS;
  test_mask =
      GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE |
      GST_SEEK_FLAG_TRICKMODE_NO_AUDIO;

  c1 = gst_caps_new_simple ("test/x-caps", "field", test_flagset_type,
      test_flags, test_mask, NULL);

  test_string = gst_caps_to_string (c1);
  fail_if (test_string == NULL);

  GST_DEBUG ("Serialised caps to %s", test_string);
  c2 = gst_caps_from_string (test_string);
  g_free (test_string);

  fail_unless (gst_caps_is_equal (c1, c2), "Caps %s != %s",
      gst_caps_to_string (c1), gst_caps_to_string (c2));

  gst_caps_unref (c1);
  gst_caps_unref (c2);
}

GST_END_TEST;

GST_START_TEST (test_intersect_caps_set_in_caps)
{
  GstCaps *superset, *subset, *intersect, *expected_intersect;

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  expected_intersect = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  /* *INDENT-ON* */

  /* Check simple intersect */
  fail_unless (gst_caps_can_intersect (subset, superset));

  intersect = gst_caps_intersect (superset, subset);

  fail_unless (gst_caps_is_equal (intersect, expected_intersect));

  gst_caps_unref (superset);
  gst_caps_unref (subset);
  gst_caps_unref (intersect);
  gst_caps_unref (expected_intersect);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[5, 10]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32;"
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  expected_intersect = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  /* *INDENT-ON* */

  /* Check intersect with multi-structure */
  fail_unless (gst_caps_can_intersect (subset, superset));

  intersect = gst_caps_intersect (superset, subset);

  fail_unless (gst_caps_is_equal (intersect, expected_intersect));

  gst_caps_unref (superset);
  gst_caps_unref (subset);
  gst_caps_unref (intersect);
  gst_caps_unref (expected_intersect);


}

GST_END_TEST;

GST_START_TEST (test_intersect_set)
{
  GstCaps *superset, *subset, *intersect, *expected_intersect;

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[5, 10]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
  "       dims-order = (string)row-major,"
  "       type = (string)float32"
  "   ]"
  "}"
);

subset = gst_caps_from_string (
  "video/x-raw,"
  " width = 10,"
  " tensors = (caps/uniquelist) {"
  "   ["
  "     tensor/strided,"
  "       tensor-id = tensor-a,"
  "       dims = <(int)3>,"
  "       dims-order = (string)row-major,"
  "       type = (string)float32"
  "   ]"
  "}"
);

expected_intersect = gst_caps_from_string (
  "video/x-raw,"
  " width = 10,"
  " tensors = (caps/uniquelist) {"
  "   ["
  "     tensor/strided,"
  "       tensor-id = tensor-a,"
  "       dims = <(int)3>,"
  "       dims-order = (string)row-major,"
  "       type = (string)float32"
  "   ]"
  "}"
);

/* *INDENT-ON* */

/* Check that a set does not intersect a set of another size, even when
 * its element matches one of the elements */
  fail_if (gst_caps_can_intersect (subset, superset));

  intersect = gst_caps_intersect (superset, subset);

  fail_unless (gst_caps_is_empty (intersect));

  gst_caps_unref (subset);
  gst_caps_unref (intersect);
  gst_caps_unref (expected_intersect);

  /* *INDENT-OFF* */
  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)7>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  expected_intersect = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)7>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check intersect set where each element of the set is matched with a
   * different element */
  fail_unless (gst_caps_can_intersect (subset, superset));

  intersect = gst_caps_intersect (superset, subset);

  fail_unless (gst_caps_is_equal (intersect, expected_intersect));

  gst_caps_unref (superset);
  gst_caps_unref (subset);
  gst_caps_unref (intersect);
  gst_caps_unref (expected_intersect);

}

GST_END_TEST;



GST_START_TEST (test_union)
{
  GstCaps *c1, *c2, *test, *expect;

  /* Test that matching bits inside the masks union OK, */
  c1 = gst_caps_from_string ("test/x-caps,field=ffd81d:0ffff0");
  c2 = gst_caps_from_string ("test/x-caps,field=0fd81f:0ffff0");

  test = gst_caps_merge (c1, c2);
  test = gst_caps_simplify (test);
  /* c1, c2 now invalid */
  fail_unless_equals_int (gst_caps_get_size (test), 1);
  gst_caps_unref (test);

  /* Test that non-intersecting sets of masked bits are OK */
  c1 = gst_caps_from_string ("test/x-caps,field=ff001d:0ffff0");
  c2 = gst_caps_from_string ("test/x-caps,field=4fd81f:f00000");
  expect = gst_caps_from_string ("test/x-caps,field=4f001d:fffff0");
  test = gst_caps_simplify (gst_caps_merge (c1, c2));
  /* c1, c2 now invalid */
  GST_LOG ("Expected caps %" GST_PTR_FORMAT " got %" GST_PTR_FORMAT "\n",
      expect, test);
  fail_unless (gst_caps_is_equal (test, expect));
  gst_caps_unref (test);
  gst_caps_unref (expect);

  /* Test that partially-intersecting sets of masked bits that match are OK */
  c1 = gst_caps_from_string ("test/x-caps,field=ff001d:0ffff0");
  c2 = gst_caps_from_string ("test/x-caps,field=4fd81f:ff0000");
  expect = gst_caps_from_string ("test/x-caps,field=4f001d:fffff0");
  test = gst_caps_simplify (gst_caps_merge (c1, c2));
  /* c1, c2 now invalid */
  GST_LOG ("Expected caps %" GST_PTR_FORMAT " got %" GST_PTR_FORMAT "\n",
      expect, test);
  fail_unless (gst_caps_is_equal (test, expect));
  gst_caps_unref (test);
  gst_caps_unref (expect);
}

GST_END_TEST;

static gboolean
_caps_is_fixed_foreach (const GstIdStr * fieldname, const GValue * value,
    gpointer unused)
{
  return gst_value_is_fixed (value);
}


GST_START_TEST (test_normalize)
{
  GstCaps *in, *norm, *out;
  guint i;

  in = gst_caps_from_string ("some/type, foo=(int){ 1 , 2 }");
  out = gst_caps_from_string ("some/type, foo=(int) 1; some/type, foo=(int) 2");
  norm = gst_caps_normalize (in);
  fail_if (gst_caps_is_empty (norm));
  fail_unless (gst_caps_is_equal (norm, out));
  for (i = 0; i < gst_caps_get_size (norm); i++) {
    GstStructure *st = gst_caps_get_structure (norm, i);
    /* Make sure all fields of all structures are fixed */
    fail_unless (gst_structure_foreach_id_str (st, _caps_is_fixed_foreach,
            NULL));
  }

  gst_caps_unref (out);
  gst_caps_unref (norm);

  in = gst_caps_from_string
      ("some/type, foo=(int){ 1 , 2 }, bar=(int){ 3, 4 }");
  out =
      gst_caps_from_string
      ("some/type, foo=(int) 1, bar=(int) 3; some/type, foo=(int) 2, bar=(int) 3;"
      "some/type, foo=(int) 1, bar=(int) 4; some/type, foo=(int) 2, bar=(int) 4;");
  norm = gst_caps_normalize (in);
  fail_if (gst_caps_is_empty (norm));
  fail_unless (gst_caps_is_equal (norm, out));
  for (i = 0; i < gst_caps_get_size (norm); i++) {
    GstStructure *st = gst_caps_get_structure (norm, i);
    /* Make sure all fields of all structures are fixed */
    fail_unless (gst_structure_foreach_id_str (st, _caps_is_fixed_foreach,
            NULL));
  }

  gst_caps_unref (out);
  gst_caps_unref (norm);

  in = gst_caps_from_string
      ("some/type, foo=(string){ 1 , 2 }, bar=(string) { 3 }");
  out =
      gst_caps_from_string
      ("some/type, foo=(string) 1, bar=(string) 3; some/type, foo=(string) 2, bar=(string) 3");
  norm = gst_caps_normalize (in);
  fail_if (gst_caps_is_empty (norm));
  fail_unless (gst_caps_is_equal (norm, out));
  for (i = 0; i < gst_caps_get_size (norm); i++) {
    GstStructure *st = gst_caps_get_structure (norm, i);
    /* Make sure all fields of all structures are fixed */
    fail_unless (gst_structure_foreach_id_str (st, _caps_is_fixed_foreach,
            NULL));
  }

  gst_caps_unref (out);
  gst_caps_unref (norm);
}

GST_END_TEST;

GST_START_TEST (test_broken)
{
  GstCaps *c1 = NULL;

  /* NULL is not valid for media_type */
  ASSERT_CRITICAL (c1 =
      gst_caps_new_simple (NULL, "field", G_TYPE_INT, 1, NULL));
  fail_if (c1);

  /* such a name is not valid, see gst_structure_validate_name() */
  ASSERT_CRITICAL (c1 =
      gst_caps_new_simple ("1#@abc", "field", G_TYPE_INT, 1, NULL));
  fail_if (c1);

  c1 = gst_caps_new_empty_simple ("test/broken-fraction");
  fail_unless (c1);
  /* denominator must be non-zero value */
  ASSERT_CRITICAL (gst_caps_set_simple (c1, "foo", GST_TYPE_FRACTION, 1, 0,
          NULL));
  gst_caps_unref (c1);
}

GST_END_TEST;

GST_START_TEST (test_features)
{
  GstCaps *c1, *c2, *c3;
  GstStructure *s1, *s2;
  GstCapsFeatures *f1, *f2;
  gchar *str1;
  static GstStaticCaps scaps =
      GST_STATIC_CAPS
      ("video/x-raw(memory:EGLImage), width=320, height=[ 240, 260 ]");

  c1 = gst_caps_new_empty ();
  fail_unless (c1 != NULL);
  s1 = gst_structure_new ("video/x-raw", "width", G_TYPE_INT, 320, "height",
      GST_TYPE_INT_RANGE, 240, 260, NULL);
  fail_unless (s1 != NULL);
  f1 = gst_caps_features_new_static_str ("memory:EGLImage", NULL);
  fail_unless (f1 != NULL);

  gst_caps_append_structure_full (c1, s1, f1);
  s2 = gst_caps_get_structure (c1, 0);
  fail_unless (s1 == s2);
  f2 = gst_caps_get_features (c1, 0);
  fail_unless (f1 == f2);

  str1 = gst_caps_to_string (c1);
  fail_unless (str1 != NULL);
  c2 = gst_caps_from_string (str1);
  fail_unless (c2 != NULL);
  g_free (str1);

  fail_unless (gst_caps_is_equal (c1, c2));
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_unless (gst_caps_can_intersect (c1, c2));

  gst_caps_unref (c2);

  c2 = gst_caps_new_empty ();
  fail_unless (c2 != NULL);
  s2 = gst_structure_new ("video/x-raw", "width", G_TYPE_INT, 320, "height",
      GST_TYPE_INT_RANGE, 240, 260, NULL);
  fail_unless (s2 != NULL);
  f2 = gst_caps_features_new_static_str ("memory:VASurface", "meta:VAMeta",
      NULL);
  fail_unless (f2 != NULL);
  gst_caps_append_structure_full (c2, s2, f2);

  fail_if (gst_caps_is_equal (c1, c2));
  fail_if (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_subset (c2, c1));
  fail_if (gst_caps_can_intersect (c1, c2));

  str1 = gst_caps_to_string (c2);
  fail_unless (str1 != NULL);
  c3 = gst_caps_from_string (str1);
  fail_unless (c3 != NULL);
  g_free (str1);

  fail_unless (gst_caps_is_equal (c2, c3));
  fail_unless (gst_caps_is_subset (c2, c3));
  fail_unless (gst_caps_is_subset (c3, c2));
  fail_unless (gst_caps_can_intersect (c2, c3));

  f1 = gst_caps_get_features (c3, 0);
  fail_unless (f1 != NULL);
  fail_if (f1 == f2);
  gst_caps_features_contains (f1, "memory:VASurface");
  gst_caps_features_remove (f1, "memory:VASurface");
  fail_if (gst_caps_is_equal (c2, c3));
  fail_if (gst_caps_is_subset (c2, c3));
  fail_if (gst_caps_is_subset (c3, c2));
  fail_if (gst_caps_can_intersect (c2, c3));

  gst_caps_unref (c3);
  gst_caps_unref (c2);

  c2 = gst_static_caps_get (&scaps);
  fail_unless (c2 != NULL);
  fail_unless (gst_caps_is_equal (c1, c2));
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_unless (gst_caps_is_subset (c2, c1));
  fail_unless (gst_caps_can_intersect (c1, c2));
  gst_caps_unref (c2);

  c2 = gst_caps_from_string
      ("video/x-raw(ANY), width=320, height=[ 240, 260 ]");
  fail_unless (c2 != NULL);
  fail_if (gst_caps_is_equal (c1, c2));
  fail_unless (gst_caps_is_subset (c1, c2));
  fail_if (gst_caps_is_subset (c2, c1));
  fail_unless (gst_caps_can_intersect (c1, c2));

  c3 = gst_caps_intersect (c1, c2);
  fail_unless (gst_caps_is_equal (c3, c1));

  gst_caps_unref (c3);
  gst_caps_unref (c2);
  gst_caps_unref (c1);

  c1 = gst_caps_from_string ("video/x-raw");
  c2 = gst_caps_from_string ("video/x-raw");

  f1 = gst_caps_get_features (c1, 0);
  gst_caps_features_add (f1, "memory:VASurface");

  fail_unless (gst_caps_features_is_equal (f1, gst_caps_get_features (c1, 0)));
  fail_if (gst_caps_can_intersect (c1, c2));

  f2 = gst_caps_get_features (c2, 0);
  fail_unless (gst_caps_features_is_equal
      (GST_CAPS_FEATURES_MEMORY_SYSTEM_MEMORY, f2));

  gst_caps_unref (c2);
  gst_caps_unref (c1);

  c1 = gst_caps_from_string ("video/x-raw");
  f1 = gst_caps_get_features (c1, 0);
  f2 = gst_caps_features_new_static_str ("memory:dmabuf", NULL);
  gst_caps_set_features (c1, 0, f2);

  gst_caps_unref (c1);

  /* gst_caps_set_features_simple() */
  c1 = gst_caps_from_string
      ("video/x-raw, format=NV12; video/x-raw, format=NV16");
  fail_unless_equals_int (gst_caps_get_size (c1), 2);

  f1 = gst_caps_features_new_static_str ("memory:EGLImage", NULL);
  gst_caps_set_features_simple (c1, f1);

  f2 = gst_caps_get_features (c1, 0);
  fail_unless (gst_caps_features_is_equal (f1, f2));
  f2 = gst_caps_get_features (c1, 1);
  fail_unless (gst_caps_features_is_equal (f1, f2));

  gst_caps_unref (c1);

  c1 = gst_caps_new_any ();
  fail_unless_equals_int (gst_caps_get_size (c1), 0);

  f1 = gst_caps_features_new_static_str ("memory:EGLImage", NULL);
  /* Nothing to set the features on, but method should still take
   * ownership of the given features */
  gst_caps_set_features_simple (c1, f1);
  fail_unless_equals_int (gst_caps_get_size (c1), 0);
  fail_unless (gst_caps_is_any (c1));

  gst_caps_unref (c1);
}

GST_END_TEST;

GST_START_TEST (test_special_caps)
{
  GstCaps *caps;

  caps = gst_caps_new_any ();
  fail_unless (gst_caps_is_any (caps));
  fail_unless (gst_caps_is_any (caps));
  fail_if (gst_caps_is_empty (caps));
  fail_unless (gst_caps_is_empty (caps) == FALSE);
  gst_caps_unref (caps);

  caps = gst_caps_new_empty ();
  fail_if (gst_caps_is_any (caps));
  fail_unless (gst_caps_is_empty (caps));
  fail_unless (gst_caps_is_empty (caps));
  gst_caps_unref (caps);
}

GST_END_TEST;

static gboolean
foreach_append_function (GstCapsFeatures * features, GstStructure * structure,
    gpointer user_data)
{
  GstCaps *caps = user_data;

  gst_caps_append_structure_full (caps, gst_structure_copy (structure),
      features ? gst_caps_features_copy (features) : NULL);

  return TRUE;
}

GST_START_TEST (test_foreach)
{
  GstCaps *caps, *caps2;

  caps =
      gst_caps_from_string
      ("video/x-raw, format=I420; video/x-raw(foo:bar); video/x-h264");
  caps2 = gst_caps_new_empty ();
  fail_unless (gst_caps_foreach (caps, foreach_append_function, caps2));
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);

  caps = gst_caps_new_empty ();
  caps2 = gst_caps_new_empty ();
  fail_unless (gst_caps_foreach (caps, foreach_append_function, caps2));
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);
}

GST_END_TEST;

static gboolean
map_function (GstCapsFeatures * features, GstStructure * structure,
    gpointer user_data)
{
  /* Remove caps features if there are any, otherwise add some dummy */
  if (gst_caps_features_contains (features, "foo:bar")) {
    gst_caps_features_remove (features, "foo:bar");
  } else {
    gst_caps_features_add (features, "foo:bar");
    gst_caps_features_remove (features, GST_CAPS_FEATURE_MEMORY_SYSTEM_MEMORY);
  }

  /* Set some dummy integer in the structure */
  gst_structure_set (structure, "foo", G_TYPE_INT, 123, NULL);

  return TRUE;
}

GST_START_TEST (test_map_in_place)
{
  GstCaps *caps, *caps2;

  caps =
      gst_caps_from_string
      ("video/x-raw, format=I420; video/x-raw(foo:bar); video/x-h264");
  caps2 =
      gst_caps_from_string
      ("video/x-raw(foo:bar), foo=(int)123, format=I420; video/x-raw, foo=(int)123; video/x-h264(foo:bar), foo=(int)123");
  fail_unless (gst_caps_map_in_place (caps, map_function, NULL));
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);

  caps = gst_caps_new_empty ();
  caps2 = gst_caps_new_empty ();
  fail_unless (gst_caps_map_in_place (caps, map_function, NULL));
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);
}

GST_END_TEST;

static gboolean
filter_map_function (GstCapsFeatures * features, GstStructure * structure,
    gpointer user_data)
{
  if (!gst_structure_has_name (structure, "video/x-raw"))
    return FALSE;

  if (!gst_caps_features_contains (features, "foo:bar"))
    return FALSE;

  /* Set some dummy integer in the structure */
  gst_structure_set (structure, "foo", G_TYPE_INT, 123, NULL);

  return TRUE;
}

GST_START_TEST (test_filter_and_map_in_place)
{
  GstCaps *caps, *caps2;

  caps =
      gst_caps_from_string
      ("video/x-raw, format=I420; video/x-raw(foo:bar); video/x-h264");
  caps2 = gst_caps_from_string ("video/x-raw(foo:bar), foo=(int)123");
  gst_caps_filter_and_map_in_place (caps, filter_map_function, NULL);
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);

  caps = gst_caps_from_string ("video/x-raw, format=I420; video/x-h264");
  caps2 = gst_caps_new_empty ();
  gst_caps_filter_and_map_in_place (caps, filter_map_function, NULL);
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);

  caps = gst_caps_new_empty ();
  caps2 = gst_caps_new_empty ();
  gst_caps_filter_and_map_in_place (caps, filter_map_function, NULL);
  fail_unless (gst_caps_is_strictly_equal (caps, caps2));
  gst_caps_unref (caps);
  gst_caps_unref (caps2);
}

GST_END_TEST;

GST_START_TEST (test_equality)
{
  GstCaps *empty1, *empty2, *any1, *any2, *caps1, *caps2, *caps3, *caps4,
      *caps5, *caps6, *caps7, *caps8, *caps9;
  GstStructure *s;

  empty1 = gst_caps_new_empty ();

  empty2 = gst_caps_new_empty ();

  any1 = gst_caps_new_any ();

  any2 = gst_caps_new_any ();
  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (s);
  gst_caps_append_structure (any2, s);
  /* should still be ANY after append */

  caps1 = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps1);

  caps2 = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps2);
  /* append an identical structure */
  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (s);
  gst_caps_append_structure (caps2, s);

  /* change field name */
  caps3 = gst_caps_new_simple ("structure", "intX", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps3);

  /* change field type */
  caps4 = gst_caps_new_simple ("structure", "int", G_TYPE_UINT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps4);

  /* change structure name */
  caps5 = gst_caps_new_simple ("structureX", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps5);

  /* change field value */
  caps6 = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 3, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps6);

  /* change caps features */
  caps7 = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps6);
  gst_caps_set_features (caps7, 0, gst_caps_features_new_any ());

  /* add structure */
  caps8 = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (caps8);
  s = gst_structure_new ("structure2", "string", G_TYPE_STRING, "val", NULL);
  fail_unless (s);
  gst_caps_append_structure (caps8, s);

  /* reverse the order of the structures */
  caps9 = gst_caps_new_simple ("structure2", "string", G_TYPE_STRING, "val",
      NULL);
  fail_unless (caps9);
  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, "float",
      G_TYPE_FLOAT, 5.7, NULL);
  fail_unless (s);
  gst_caps_append_structure (caps9, s);

  fail_unless (gst_caps_is_equal (empty1, empty2) == TRUE);
  fail_unless (gst_caps_is_strictly_equal (empty1, empty2) == TRUE);
  fail_unless (gst_caps_is_equal (empty1, any1) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, any1) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, any2) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, any2) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps1) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps1) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps2) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps2) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps3) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps3) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps4) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps4) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps5) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps5) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps6) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps6) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps7) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps7) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps8) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps8) == FALSE);
  fail_unless (gst_caps_is_equal (empty1, caps9) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (empty1, caps9) == FALSE);

  fail_unless (gst_caps_is_equal (any1, any2) == TRUE);
  fail_unless (gst_caps_is_strictly_equal (any1, any2) == TRUE);
  fail_unless (gst_caps_is_equal (any1, caps1) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps1) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps2) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps2) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps3) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps3) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps4) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps4) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps5) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps5) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps6) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps6) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps7) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps7) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps8) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps8) == FALSE);
  fail_unless (gst_caps_is_equal (any1, caps9) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any1, caps9) == FALSE);

  fail_unless (gst_caps_is_equal (any2, caps1) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps1) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps2) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps2) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps3) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps3) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps4) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps4) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps5) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps5) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps6) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps6) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps7) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps7) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps8) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps8) == FALSE);
  fail_unless (gst_caps_is_equal (any2, caps9) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (any2, caps9) == FALSE);

  /* caps1 and caps2 are equal, but not strictly equal because one has
   * two copies of the same structure */
  fail_unless (gst_caps_is_equal (caps1, caps2) == TRUE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps2) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps3) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps3) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps4) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps4) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps5) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps5) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps6) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps6) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps7) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps7) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps8) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps8) == FALSE);
  fail_unless (gst_caps_is_equal (caps1, caps9) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps1, caps9) == FALSE);

  fail_unless (gst_caps_is_equal (caps2, caps3) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps3) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps4) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps4) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps5) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps5) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps6) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps6) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps7) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps7) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps8) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps8) == FALSE);
  fail_unless (gst_caps_is_equal (caps2, caps9) == FALSE);
  fail_unless (gst_caps_is_strictly_equal (caps2, caps9) == FALSE);

  /* caps8 and caps9 are equal, but not strictly equal because their
   * order of structures is different */
  fail_unless (gst_caps_is_equal (caps8, caps9) == TRUE);
  fail_unless (gst_caps_is_strictly_equal (caps8, caps9) == FALSE);

  gst_caps_unref (empty1);
  gst_caps_unref (empty2);
  gst_caps_unref (any1);
  gst_caps_unref (any2);
  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (caps3);
  gst_caps_unref (caps4);
  gst_caps_unref (caps5);
  gst_caps_unref (caps6);
  gst_caps_unref (caps7);
  gst_caps_unref (caps8);
  gst_caps_unref (caps9);
}

GST_END_TEST;

GST_START_TEST (test_remains_any)
{
  GstCaps *any, *caps;
  GstStructure *s;

  /* test append structure to ANY */
  any = gst_caps_new_any ();
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (s);
  gst_caps_append_structure (any, s);
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (s);
  gst_caps_append_structure_full (any, s, gst_caps_features_new_any ());
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  /* test merge structure with ANY */
  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (s);
  any = gst_caps_merge_structure (any, s);
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  s = gst_structure_new ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (s);
  any = gst_caps_merge_structure_full (any, s, gst_caps_features_new_any ());
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  /* test appending non-ANY to ANY */
  caps = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (caps);
  gst_caps_append (any, caps);
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  /* test merging non-ANY with ANY */
  caps = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (caps);
  any = gst_caps_merge (any, caps);
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  caps = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (caps);
  any = gst_caps_merge (caps, any);
  fail_unless (gst_caps_is_any (any));
  fail_if (gst_caps_get_size (any));
  ASSERT_CRITICAL (gst_caps_get_structure (any, 0));

  gst_caps_unref (any);

  /* test appending ANY to non-ANY */
  caps = gst_caps_new_simple ("structure", "int", G_TYPE_INT, 4, NULL);
  fail_unless (caps);
  fail_unless_equals_int (gst_caps_get_size (caps), 1);
  fail_unless (gst_caps_get_structure (caps, 0));
  gst_caps_append (caps, gst_caps_new_any ());
  fail_unless (gst_caps_is_any (caps));
  fail_if (gst_caps_get_size (caps));
  ASSERT_CRITICAL (gst_caps_get_structure (caps, 0));

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_fixed)
{
  GstCaps *caps;

  caps =
      gst_caps_from_string
      ("video/x-raw, format=I420; video/x-raw(foo:bar); video/x-h264");
  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps = gst_caps_new_any ();
  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps = gst_caps_from_string ("ANY");
  fail_unless (gst_caps_is_any (caps));
  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps = gst_caps_from_string ("video/x-raw, format=I420");
  fail_unless (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps = gst_caps_from_string ("video/x-raw, f=<0, [5, MAX]>");
  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps =
      gst_caps_from_string
      ("video/x-raw, tensor=(GstCaps)[tensor/strided, dims=<0, [5, MAX]>]");
  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  caps =
      gst_caps_from_string
      ("video/x-raw, tensor = (GstCaps)[tensor/strided, dims=<0, 5>]");
  fail_unless (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  /* *INDENT-OFF* */
  caps = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  fail_if (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

  /* *INDENT-OFF* */
  caps = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)1>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  fail_unless (gst_caps_is_fixed (caps));
  gst_caps_unref (caps);

}

GST_END_TEST;


GST_START_TEST (test_nested)
{
  GstCaps *caps1, *caps2, *caps3, *caps4, *capsi1, *capsi2, *capsi3;

  /* *INDENT-OFF* */
  caps1 = gst_caps_from_string (
            "data/tensors, "
              "model-name=ssd,"
              "data=(GstStructure)["
                "tensors,"
                  "tensor-a=(GstStructure)["
                    "tensor/raw,"
                      "dims=<1>,"
                      "type=uint32"
                  "],"
                  "tensor-b=(GstStructure)["
                    "tensor/raw,"
                      "dims=<1>,"
                      "type=uint32"
                  "]"
              "]");

  fail_unless (gst_caps_is_fixed (caps1));
  caps2 = gst_caps_from_string (
            "data/tensors, "
              "model-name=ssd,"
              "data=(GstStructure)["
                "tensors,"
                  "tensor-b=(GstStructure)["
                    "tensor/raw,"
                      "type=uint32"
                  "]"
              "]");

  capsi1 = gst_caps_intersect (caps1, caps2);
  fail_unless (gst_caps_is_equal (capsi1, caps1));

  capsi2 = gst_caps_intersect (caps2, caps1);
  fail_unless (gst_caps_is_equal (capsi2, caps1));

  fail_unless (gst_caps_is_equal (capsi2, capsi1));

  caps3 = gst_caps_from_string (
    "video/x-raw, " \
      "tensors=(GstCaps)" \
        "data/tensors," \
          "model-name=(string)ssd," \
          "data=(structure)[" \
            "tensors," \
              "num-detections=(structure)[" \
                "tensor/raw," \
                  "dims=(int)<1>," \
                  "type=(string)uint32;]," \
              "scores=(structure)[" \
                "tensor/raw," \
                  "dims=(int)<0,1>," \
                  "type=(string)float32;]," \
              "boundingboxes=(structure)[" \
                "tensor/raw," \
                  "dims=(int)<0,4>," \
                  "type=(string)float32;]," \
            "classes=(structure)[" \
              "tensor/raw," \
                "dims=(int)< 0, 1 >, " \
                "type=(string)uint32;];" \
          "]"
      );

  caps4 = gst_caps_from_string (
      "video/x-raw, " \
        "tensors=(GstCaps)" \
          "data/tensors," \
            "model-name=(string)ssd," \
            "data=(structure)[" \
              "tensors," \
                "num-detections=(structure)[" \
                  "tensor/raw," \
                    "type=(string)uint32;]," \
                "scores=(structure)[" \
                  "tensor/raw," \
                    "dims=(int)<0,1>," \
                    "type=(string)float32;]," \
                "boundingboxes=(structure)[" \
                  "tensor/raw," \
                    "dims=(int)<0,4>," \
                    "type=(string)float32;]," \
              "classes=(structure)[" \
                "tensor/raw," \
                  "dims=(int)< 0, 1 >, " \
                  "type=(string)uint32;];" \
            "]"
      );

  /* *INDENT-ON* */

  capsi3 = gst_caps_intersect (caps3, caps4);

  fail_unless (gst_caps_is_empty (capsi3) == FALSE);
  fail_unless (gst_caps_is_equal (capsi3, caps3));

  gst_caps_unref (caps1);
  gst_caps_unref (caps2);
  gst_caps_unref (caps3);
  gst_caps_unref (caps4);
  gst_caps_unref (capsi1);
  gst_caps_unref (capsi2);
  gst_caps_unref (capsi3);
}

GST_END_TEST;

GST_START_TEST (test_array_subset)
{
  GstCaps *superset, *subset;

  superset = gst_caps_from_string ("tensor/strided,"
      "dims=<(int)[0,1], (int)[1,9999]>");

  subset = gst_caps_from_string ("tensor/strided, dims=<1, 1000>");

  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  superset = gst_caps_from_string ("tensor/strided,"
      "dims=<(int)1, (int)[1,9999]>");

  subset = gst_caps_from_string ("tensor/strided, dims=<1, 1000>");

  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

}

GST_END_TEST;

GST_START_TEST (test_caps_in_set_in_caps_subset)
{
  GstCaps *superset, *subset;

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

/* Check simple subset */
  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)10>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check we non-subset are found */
  fail_if (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32;"
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[5, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)10>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check superset with alternative option work */
  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-b,"
    "       dims = <(int)[1, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)10>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check one field not matching */
  fail_if (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       dims = <(int)10>,"
    "       tensor-id = tensor-a,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check order of field have not impact */
  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-b,"
    "       dims = <(int)[1, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)10>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check that a superset that contains more elements than the subset
   * is not a superset. Sets are matched element for element. */
  fail_if (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-b,"
    "       dims = <(int)[1, 15]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-b,"
    "       dims = <(int)7>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* multiple element in the set */
  fail_unless (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

  /* *INDENT-OFF* */
  superset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)[1, 5]>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );

  subset = gst_caps_from_string (
    "video/x-raw,"
    " width = 10,"
    " tensors = (caps/uniquelist) {"
    "   ["
    "     tensor/strided,"
    "       tensor-id = tensor-a,"
    "       dims = <(int)3>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ], ["
    "     tensor/strided,"
    "       tensor-id = tensor-b,"
    "       dims = <(int)7>,"
    "       dims-order = (string)row-major,"
    "       type = (string)float32"
    "   ]"
    "}"
  );
  /* *INDENT-ON* */

  /* Check of subset contain more then superset */
  fail_if (gst_caps_is_subset (subset, superset));

  gst_caps_unref (superset);
  gst_caps_unref (subset);

}

GST_END_TEST;

/* *INDENT-OFF* */
#define GROUP_TENSOR(id, dims) \
  "[tensor/strided, tensor-id=" id ", dims=<(int)" dims ">," \
  " dims-order=(string)row-major, type=(string)float32]"
/* *INDENT-ON* */

/* Check whether the caps of upstream, holding a group of tensors, match the
 * caps of a template holding a group.  gst_caps_can_intersect () and
 * gst_caps_intersect () must give the same answer, and when the group matches
 * the intersection is the upstream caps. */
static void
check_tensor_group (const gchar * upstream_members,
    const gchar * template_members, gboolean expected)
{
  GstCaps *upstream, *template_caps, *intersection;
  gchar *str;

  str = g_strdup_printf ("video/x-raw, width=10, "
      "tensors=(caps/uniquelist){ %s }", upstream_members);
  upstream = gst_caps_from_string (str);
  g_free (str);
  str = g_strdup_printf ("video/x-raw, width=10, "
      "tensors=(caps/uniquelist){ %s }", template_members);
  template_caps = gst_caps_from_string (str);
  g_free (str);
  fail_unless (upstream != NULL && template_caps != NULL);

  intersection = gst_caps_intersect (upstream, template_caps);

  fail_unless (gst_caps_is_subset (upstream, template_caps) == expected,
      "%s in %s: is_subset is not %d", upstream_members, template_members,
      expected);
  fail_unless (gst_caps_can_intersect (upstream, template_caps) == expected,
      "%s and %s: can_intersect is not %d", upstream_members,
      template_members, expected);
  fail_unless (gst_caps_is_empty (intersection) == !expected,
      "%s and %s: intersection is not %s", upstream_members,
      template_members, expected ? "upstream" : "empty");
  if (expected)
    fail_unless (gst_caps_is_equal (intersection, upstream));

  gst_caps_unref (intersection);
  gst_caps_unref (template_caps);
  gst_caps_unref (upstream);
}

/* Verify that a tensor group in caps is matched exactly, with the same number
 * of tensors, each tensor of upstream matching a different tensor of the
 * template. Alternatives for a tensor are expressed inside the group or with
 * alternatives structure. */
GST_START_TEST (test_tensor_group_exact_match)
{
  /* Same tensors */
  check_tensor_group (GROUP_TENSOR ("a", "3"), GROUP_TENSOR ("a", "[1,5]"),
      TRUE);
  check_tensor_group (GROUP_TENSOR ("a", "3") ", " GROUP_TENSOR ("b", "4"),
      GROUP_TENSOR ("b", "[1,5]") ", " GROUP_TENSOR ("a", "[1,5]"), TRUE);

  /* A group with an extra or a missing tensor is another group */
  check_tensor_group (GROUP_TENSOR ("a", "3"),
      GROUP_TENSOR ("a", "[1,5]") ", " GROUP_TENSOR ("b", "[1,5]"), FALSE);
  check_tensor_group (GROUP_TENSOR ("a", "3") ", " GROUP_TENSOR ("b", "4"),
      GROUP_TENSOR ("a", "[1,5]"), FALSE);

  /* Two tensors of upstream can not match the same tensor of the template */
  check_tensor_group (GROUP_TENSOR ("a", "3") ", " GROUP_TENSOR ("a", "4"),
      GROUP_TENSOR ("a", "[1,5]") ", " GROUP_TENSOR ("a", "9"), FALSE);

  /* A tensor of the template with alternatives matches either of them */
  check_tensor_group (GROUP_TENSOR ("a", "3"),
      "[tensor/strided, tensor-id=a, dims=<(int)3>,"
      " dims-order=(string)row-major, type=(string)float32;"
      " tensor/strided, tensor-id=a, dims=<(int)1,(int)3>,"
      " dims-order=(string)row-major, type=(string)float32]", TRUE);
  check_tensor_group (GROUP_TENSOR ("b", "3"),
      "[tensor/strided, tensor-id=a, dims=<(int)3>,"
      " dims-order=(string)row-major, type=(string)float32;"
      " tensor/strided, tensor-id=a, dims=<(int)1,(int)3>,"
      " dims-order=(string)row-major, type=(string)float32]", FALSE);
}

GST_END_TEST;


static Suite *
gst_caps_suite (void)
{
  Suite *s = suite_create ("GstCaps");
  TCase *tc_chain = tcase_create ("operations");

  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_from_string);
  tcase_add_test (tc_chain, test_from_string_invalid_structure_name);
  tcase_add_test (tc_chain, test_double_append);
  tcase_add_test (tc_chain, test_mutability);
  tcase_add_test (tc_chain, test_static_caps);
  tcase_add_test (tc_chain, test_static_caps_nested_may_be_leaked);
  tcase_add_test (tc_chain, test_simplify);
  tcase_add_test (tc_chain, test_truncate);
  tcase_add_test (tc_chain, test_fixate);
  tcase_add_test (tc_chain, test_subset);
  tcase_add_test (tc_chain, test_subset_duplication);
  tcase_add_test (tc_chain, test_merge_fundamental);
  tcase_add_test (tc_chain, test_merge_same);
  tcase_add_test (tc_chain, test_merge_subset);
  tcase_add_test (tc_chain, test_intersect);
  tcase_add_test (tc_chain, test_intersect2);
  tcase_add_test (tc_chain, test_intersect_list_duplicate);
  tcase_add_test (tc_chain, test_intersect_zigzag);
  tcase_add_test (tc_chain, test_intersect_first);
  tcase_add_test (tc_chain, test_intersect_first2);
  tcase_add_test (tc_chain, test_intersect_duplication);
  tcase_add_test (tc_chain, test_intersect_flagset);
  tcase_add_test (tc_chain, test_intersect_set);
  tcase_add_test (tc_chain, test_intersect_caps_set_in_caps);
  tcase_add_test (tc_chain, test_union);
  tcase_add_test (tc_chain, test_normalize);
  tcase_add_test (tc_chain, test_broken);
  tcase_add_test (tc_chain, test_features);
  tcase_add_test (tc_chain, test_special_caps);
  tcase_add_test (tc_chain, test_foreach);
  tcase_add_test (tc_chain, test_map_in_place);
  tcase_add_test (tc_chain, test_filter_and_map_in_place);
  tcase_add_test (tc_chain, test_equality);
  tcase_add_test (tc_chain, test_remains_any);
  tcase_add_test (tc_chain, test_fixed);
  tcase_add_test (tc_chain, test_nested);
  tcase_add_test (tc_chain, test_array_subset);
  tcase_add_test (tc_chain, test_caps_in_set_in_caps_subset);
  tcase_add_test (tc_chain, test_tensor_group_exact_match);

  return s;
}

GST_CHECK_MAIN (gst_caps);

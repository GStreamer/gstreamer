/* GStreamer
 * Copyright (C) <2004> David Schleef <david at schleef dot org>
 * Copyright (C) <2005> Thomas Vander Stichele <thomas at apestaart dot org>
 *
 * gstvalue.c: Unit tests for GstValue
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

#define GLIB_DISABLE_DEPRECATION_WARNINGS
#include <gst/check/gstcheck.h>


GST_START_TEST (test_deserialize_buffer)
{
  GValue value = { 0 };
  GstBuffer *buf;
  guint8 data[8];
  guint64 val;

  g_value_init (&value, GST_TYPE_BUFFER);
  fail_unless (gst_value_deserialize (&value, "1234567890abcdef"));
  /* does not increase the refcount */
  buf = GST_BUFFER (g_value_get_boxed (&value));
  ASSERT_MINI_OBJECT_REFCOUNT (buf, "buffer", 1);

  /* does not increase the refcount */
  buf = gst_value_get_buffer (&value);
  ASSERT_MINI_OBJECT_REFCOUNT (buf, "buffer", 1);

  gst_buffer_extract (buf, 0, data, 8);
  val = GST_READ_UINT64_BE (data);
  fail_unless_equals_uint64 (val, G_GUINT64_CONSTANT (0x1234567890abcdef));

  /* cleanup */
  g_value_unset (&value);
}

GST_END_TEST;

/* create and serialize a buffer */
GST_START_TEST (test_serialize_buffer)
{
  GValue value = { 0 };
  GstBuffer *buf;
  gchar *serialized;
  const guint8 buf_data[8] = { 0x12, 0x34, 0x56, 0x78, 0x90, 0xab, 0xcd, 0xef };
  gint len;

  len = sizeof (buf_data);
  buf = gst_buffer_new_and_alloc (len);

  gst_buffer_fill (buf, 0, (gchar *) buf_data, len);

  ASSERT_MINI_OBJECT_REFCOUNT (buf, "buffer", 1);

  /* and assign buffer to mini object */
  g_value_init (&value, GST_TYPE_BUFFER);
  gst_value_take_buffer (&value, buf);
  ASSERT_MINI_OBJECT_REFCOUNT (buf, "buffer", 1);

  /* now serialize it */
  serialized = gst_value_serialize (&value);
  GST_DEBUG ("serialized buffer to %s", serialized);
  fail_unless (serialized != NULL);
  fail_unless_equals_string (serialized, "1234567890abcdef");

  /* refcount should not change */
  ASSERT_MINI_OBJECT_REFCOUNT (buf, "buffer", 1);

  /* cleanup */
  g_free (serialized);
  g_value_unset (&value);

  /* take NULL buffer */
  g_value_init (&value, GST_TYPE_BUFFER);
  GST_DEBUG ("setting NULL buffer");
  gst_value_take_buffer (&value, NULL);

  /* now serialize it */
  GST_DEBUG ("serializing NULL buffer");
  serialized = gst_value_serialize (&value);
  /* should return NULL */
  fail_unless (serialized == NULL);

  g_free (serialized);
  g_value_unset (&value);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gint64)
{
  GValue value = { 0 };
  const char *strings[] = {
    "12345678901",
    "-12345678901",
    "1152921504606846976",
    "-1152921504606846976",
  };
  gint64 results[] = {
    12345678901LL,
    -12345678901LL,
    1152921504606846976LL,
    -1152921504606846976LL,
  };
  int i;

  g_value_init (&value, G_TYPE_INT64);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_int64 (&value) == results[i],
        "resulting value is %" G_GINT64_FORMAT ", not %" G_GINT64_FORMAT
        ", for string %s (%d)", g_value_get_int64 (&value),
        results[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_guint64)
{
  GValue value = { 0 };
  const char *strings[] = {
    "0xffffffffffffffff",
    "9223372036854775810",
    "-9223372036854775810",
    "-1",
    "1",
    "-0",
  };
  guint64 results[] = {
    0xffffffffffffffffULL,
    9223372036854775810ULL,
    9223372036854775806ULL,
    (guint64) - 1,
    1,
    0,
  };
  int i;

  g_value_init (&value, G_TYPE_UINT64);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_uint64 (&value) == results[i],
        "resulting value is %" G_GUINT64_FORMAT ", not %" G_GUINT64_FORMAT
        ", for string %s (%d)", g_value_get_uint64 (&value),
        results[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_guchar)
{
  GValue value = { 0 };
  const char *strings[] = {
    "0xff",
    "255",
    "-1",
    "1",
    "-0",
  };
  guchar results[] = {
    0xff,
    255,
    (guchar) - 1,
    1,
    0,
  };
  int i;

  g_value_init (&value, G_TYPE_UCHAR);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_uchar (&value) == results[i],
        "resulting value is %u not %u, for string %s (%d)",
        g_value_get_uchar (&value), results[i], strings[i], i);
  }

  /* test serialisation as well while we're at it */
  {
    gchar *str;
    GValue value = { 0 };
    g_value_init (&value, G_TYPE_UCHAR);

    g_value_set_uchar (&value, 255);
    str = gst_value_serialize (&value);

    fail_unless_equals_string (str, "255");
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gstfraction)
{
  GValue value = { 0 };
  const char *strings[] = {
    "4/5",
    "-8/9"
  };
  gint64 result_numers[] = {
    4,
    -8
  };
  gint64 result_denoms[] = {
    5,
    9
  };

  int i;

  g_value_init (&value, GST_TYPE_FRACTION);
  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (gst_value_get_fraction_numerator (&value) == result_numers[i],
        "resulting numerator value is %d, not %" G_GINT64_FORMAT
        ", for string %s (%d)", gst_value_get_fraction_numerator (&value),
        result_numers[i], strings[i], i);
    fail_unless (gst_value_get_fraction_denominator (&value) ==
        result_denoms[i],
        "resulting denominator value is %d, not %" G_GINT64_FORMAT
        ", for string %s (%d)", gst_value_get_fraction_denominator (&value),
        result_denoms[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gint)
{
  GValue value = { 0 };
  const char *strings[] = {
    "123456",
    "-123456",
    "0xFFFF",
    "0x0000FFFF",
    /* a positive long long, serializing to highest possible positive sint */
    "0x7FFFFFFF",
    /* a positive long long, serializing to lowest possible negative sint */
    "0x80000000",
    /* a negative long long, serializing to lowest possible negative sint */
    "0xFFFFFFFF80000000",
    "0xFF000000",
    /* a positive long long serializing to -1 */
    "0xFFFFFFFF",
    "0xFFFFFFFF",
    /* a negative long long serializing to -1 */
    "0xFFFFFFFFFFFFFFFF",
    "0xFFFFFFFFFFFFFFFF",
    "0xEFFFFFFF",
  };
  /* some casts need to be explicit because of unsigned -> signed */
  gint results[] = {
    123456,
    -123456,
    0xFFFF,
    0xFFFF,
    0x7FFFFFFF,
    (gint) 0x80000000,
    (gint) 0x80000000,
    (gint) 0xFF000000,
    -1,
    (gint) 0xFFFFFFFF,
    -1,
    (gint) 0xFFFFFFFFFFFFFFFFLL,
    (gint) 0xEFFFFFFF,
  };
  int i;

  g_value_init (&value, G_TYPE_INT);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_int (&value) == results[i],
        "resulting value is %d, not %d, for string %s (%d)",
        g_value_get_int (&value), results[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gint_failures)
{
  GValue value = { 0 };
  const char *strings[] = {
    "-",                        /* not a complete number */
    "- TEST",                   /* not a complete number */
    "0x0000000100000000",       /* lowest long long that cannot fit in 32 bits */
    "0xF000000000000000",
    "0xFFFFFFF000000000",
    "0xFFFFFFFF00000000",
    "0x10000000000000000",      /* first number too long to fit into a long long */
    /* invent a new processor first before trying to make this one pass */
    "0x10000000000000000000000000000000000000000000",
  };
  int i;

  g_value_init (&value, G_TYPE_INT);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_if (gst_value_deserialize (&value, strings[i]),
        "deserialized %s (%d), while it should have failed", strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_unterminated_string_failures)
{
  GValue value = G_VALUE_INIT;
  const char *strings[] = {
    "\"unterminated",           /* quoted string without closing quote */
    "\"unterminated\\",         /* trailing escape eats the terminator */
    "{ \"unterminated }",       /* unterminated string as a list element */
  };
  int i;

  /* On failure the destination keeps the type it was initialized to and
   * holds no value, so a storage-allocating type must have released what
   * its init allocated. */
  g_value_init (&value, GST_TYPE_LIST);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_if (gst_value_deserialize (&value, strings[i]),
        "deserialized %s (%d), while it should have failed", strings[i], i);
    fail_unless_equals_int (G_VALUE_TYPE (&value), GST_TYPE_LIST);
    fail_unless (G_VALUE_HOLDS (&value, GST_TYPE_LIST));
    fail_unless_equals_int (gst_value_list_get_size (&value), 0);
  }

  g_value_unset (&value);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_list_element_failures)
{
  const char *strings[] = {
    "f/x,f={(list)",            /* element cast to a list at end of input */
    "f/x,f={ (string) \"unterminated }",        /* unterminated string element */
    "f/x,f={ (int) 1, \"unterminated }",        /* bad element after a good one */
  };
  int i;

  /* Structure fields are parsed into a not-yet-initialized GValue: on
   * failure it must be left unset again, with no element storage leaked
   * by the failed element parse. */
  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    GstStructure *s = gst_structure_from_string (strings[i], NULL);
    fail_if (s != NULL, "parsed %s (%d), while it should have failed",
        strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_guint)
{
  GValue value = { 0 };
  const char *strings[] = {
    "123456",
    "-123456",
    "0xFFFF",
    "0x0000FFFF",
    /* a positive long long, serializing to highest possible positive sint */
    "0x7FFFFFFF",
    /* a positive long long, serializing to lowest possible negative sint */
    "0x80000000",
    "2147483648",
    /* a negative long long, serializing to lowest possible negative sint */
    "0xFFFFFFFF80000000",
    /* a value typically used for rgb masks */
    "0xFF000000",
    /* a positive long long serializing to highest possible positive uint */
    "0xFFFFFFFF",
    "0xFFFFFFFF",
    /* a negative long long serializing to highest possible positive uint */
    "0xFFFFFFFFFFFFFFFF",
    "0xEFFFFFFF",
  };
  guint results[] = {
    123456,
    (guint) - 123456,
    0xFFFF,
    0xFFFF,
    0x7FFFFFFF,
    0x80000000,
    (guint) 2147483648LL,
    0x80000000,
    0xFF000000,
    0xFFFFFFFF,
    G_MAXUINT,
    (guint) 0xFFFFFFFFFFFFFFFFLL,
    0xEFFFFFFF,
  };
  int i;

  g_value_init (&value, G_TYPE_UINT);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_uint (&value) == results[i],
        "resulting value is %d, not %d, for string %s (%d)",
        g_value_get_uint (&value), results[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_guint_failures)
{
  GValue value = { 0 };
  const char *strings[] = {
    "-",                        /* not a complete number */
    "- TEST",                   /* not a complete number */
#if 0
/* FIXME: these values should not be deserializable, since they overflow
 * the target format */
    "0x0000000100000000",       /* lowest long long that cannot fit in 32 bits */
    "0xF000000000000000",
    "0xFFFFFFF000000000",
    "0xFFFFFFFF00000000",
    "0x10000000000000000",      /* first number too long to fit into a long long */
    /* invent a new processor first before trying to make this one pass */
    "0x10000000000000000000000000000000000000000000",
#endif
  };
  int i;

  g_value_init (&value, G_TYPE_UINT);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_if (gst_value_deserialize (&value, strings[i]),
        "deserialized %s (%d), while it should have failed", strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_serialize_flags)
{
  GValue value = { 0 };
  gchar *string;
  GstSeekFlags flags[] = {
    0,
    GST_SEEK_FLAG_NONE,
    GST_SEEK_FLAG_FLUSH,
    GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE,
  };
  const char *results[] = {
    "GST_SEEK_FLAG_NONE",
    "GST_SEEK_FLAG_NONE",
    "GST_SEEK_FLAG_FLUSH",
    "GST_SEEK_FLAG_FLUSH+GST_SEEK_FLAG_ACCURATE",
  };
  int i;

  g_value_init (&value, GST_TYPE_SEEK_FLAGS);

  for (i = 0; i < G_N_ELEMENTS (flags); ++i) {
    g_value_set_flags (&value, flags[i]);
    string = gst_value_serialize (&value);
    fail_if (string == NULL, "could not serialize flags %d", i);
    fail_unless (strcmp (string, results[i]) == 0,
        "resulting value is %s, not %s, for flags #%d", string, results[i], i);
    g_free (string);
  }
}

GST_END_TEST;

GST_START_TEST (test_serialize_flags_invalid)
{
#ifndef G_DISABLE_CHECKS
  GValue value = { 0 };
  gchar *string;

  g_value_init (&value, GST_TYPE_SEEK_FLAGS);

  /* Invalid value */
  g_value_set_flags (&value, 1 << 20);
  ASSERT_CRITICAL (string = gst_value_serialize (&value));
  fail_if (string == NULL, "could not serialize invalid flags");
  fail_unless (strcmp (string, "0") == 0,
      "resulting value is %s, not 0, for invalid flags", string);
  g_free (string);

  /* Valid & invalid value */
  g_value_set_flags (&value, GST_SEEK_FLAG_FLUSH | 1 << 20);
  ASSERT_CRITICAL (string = gst_value_serialize (&value));
  fail_if (string == NULL, "could not serialize invalid flags");
  fail_unless (strcmp (string, "0") == 0,
      "resulting value is %s, not 0, for invalid flags", string);
  g_free (string);
#endif
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_set)
{
  GValue set = { 0 };
  GValue val = { 0 };
  gchar *str;

  GValue res = { 0 };

  g_value_init (&set, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val, G_TYPE_INT);
  g_value_set_int (&val, 1);
  gst_value_unique_list_append_value (&set, &val);

  str = gst_value_serialize (&set);

  fail_unless (g_strcmp0 (str, "(/uniquelist){ (int)1 }") == 0);
  g_value_init (&res, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&res, str));
  fail_unless (gst_value_compare (&res, &set) == GST_VALUE_EQUAL);

  g_value_unset (&set);
  g_value_unset (&val);
  g_value_unset (&res);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_flags)
{
  GValue value = { 0 };
  const char *strings[] = {
    "",
    "0",
    "GST_SEEK_FLAG_NONE",
    "GST_SEEK_FLAG_FLUSH",
    "0xf",
    "15",
    "GST_SEEK_FLAG_FLUSH+GST_SEEK_FLAG_ACCURATE",
  };
  GstSeekFlags results[] = {
    GST_SEEK_FLAG_NONE,
    GST_SEEK_FLAG_NONE,
    GST_SEEK_FLAG_NONE,
    GST_SEEK_FLAG_FLUSH,
    0xf,
    15,
    GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_ACCURATE,
  };
  int i;

  g_value_init (&value, GST_TYPE_SEEK_FLAGS);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_flags (&value) == results[i],
        "resulting value is %d, not %d, for string %s (%d)",
        g_value_get_flags (&value), results[i], strings[i], i);
  }

  fail_if (gst_value_deserialize (&value, "foo"),
      "flag deserializing for bogus value should have failed!");
  fail_if (gst_value_deserialize (&value, "GST_SEEK_FLAG_FLUSH+foo"),
      "flag deserializing for bogus value should have failed!");
  fail_if (gst_value_deserialize (&value,
          "GST_SEEK_FLAG_FLUSH+foo+GST_SEEK_FLAG_ACCURATE"),
      "flag deserializing for bogus value should have failed!");
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gtype)
{
  GValue value = { 0 };
  const char *strings[] = {
    "gchararray",
    "gint",
  };
  GType results[] = {
    G_TYPE_STRING,
    G_TYPE_INT,
  };
  int i;

  g_value_init (&value, G_TYPE_GTYPE);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (g_value_get_gtype (&value) == results[i],
        "resulting value is %" G_GSIZE_FORMAT ", not %" G_GSIZE_FORMAT
        ", for string %s (%d)",
        g_value_get_gtype (&value), results[i], strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_gtype_failures)
{
  GValue value = { 0 };
  const char *strings[] = {
    "-",                        /* not a gtype */
  };
  int i;

  g_value_init (&value, G_TYPE_GTYPE);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_if (gst_value_deserialize (&value, strings[i]),
        "deserialized %s (%d), while it should have failed", strings[i], i);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_bitmask)
{
  GValue value = { 0 };
  const char *strings[] = {
    "0xffffffffffffffff",
    "0x1234567890ABCDEF",
  };
  guint64 results[] = {
    0xffffffffffffffffULL,
    0x1234567890ABCDEFULL,
  };
  int i;

  g_value_init (&value, GST_TYPE_BITMASK);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    fail_unless (gst_value_deserialize (&value, strings[i]),
        "could not deserialize %s (%d)", strings[i], i);
    fail_unless (gst_value_get_bitmask (&value) == results[i],
        "resulting value is 0x%016" G_GINT64_MODIFIER "x, not 0x%016"
        G_GINT64_MODIFIER "x, for string %s (%d)",
        gst_value_get_bitmask (&value), results[i], strings[i], i);
  }
}

GST_END_TEST;

static void
check_flagset_mask_serialisation (GValue * value, guint test_flags,
    guint test_mask)
{
  gchar *string;
  gst_value_set_flagset (value, test_flags, test_mask);

  /* Normalise our test flags against the mask now for easier testing,
   * as that's what we expect to get back from the flagset after it
   * normalises internally */
  test_flags &= test_mask;

  /* Check the values got stored correctly */
  fail_unless (gst_value_get_flagset_flags (value) == test_flags,
      "resulting flags value is 0x%u, not 0x%x",
      gst_value_get_flagset_flags (value), test_flags);
  fail_unless (gst_value_get_flagset_mask (value) == test_mask,
      "resulting mask is 0x%u, not 0x%x",
      gst_value_get_flagset_mask (value), test_mask);

  string = gst_value_serialize (value);
  fail_if (string == NULL, "could not serialize flagset");

  GST_DEBUG ("Serialized flagset to: %s", string);

  fail_unless (gst_value_deserialize (value, string),
      "could not deserialize %s", string);

  fail_unless (gst_value_get_flagset_flags (value) == test_flags,
      "resulting flags value is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_flags (value), test_flags, string);

  fail_unless (gst_value_get_flagset_mask (value) == test_mask,
      "resulting mask is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_mask (value), test_mask, string);

  g_free (string);
}

GST_START_TEST (test_flagset)
{
  GValue value = G_VALUE_INIT;
  GValue value2 = G_VALUE_INIT;
  GValue dest = G_VALUE_INIT;
  gchar *string;
  GType test_flagset_type;
  guint test_flags, test_mask;

  /* Test serialisation of abstract type */
  g_value_init (&value, GST_TYPE_FLAG_SET);

  test_flags = 0xf1f1;
  test_mask = 0xffff;

  gst_value_set_flagset (&value, test_flags, test_mask);
  string = gst_value_serialize (&value);
  fail_if (string == NULL, "could not serialize flagset");

  fail_unless (gst_value_deserialize (&value, string),
      "could not deserialize %s", string);

  fail_unless (gst_value_get_flagset_flags (&value) == test_flags,
      "resulting value is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_flags (&value), test_flags, string);

  fail_unless (gst_value_get_flagset_mask (&value) == test_mask,
      "resulting value is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_mask (&value), test_mask, string);

  g_free (string);
  g_value_unset (&value);

  /* Check we can't wrap a random non-flags type */
  ASSERT_CRITICAL (gst_flagset_register (GST_TYPE_OBJECT));

  test_flagset_type = gst_flagset_register (GST_TYPE_SEEK_FLAGS);

  fail_unless (g_type_is_a (test_flagset_type, GST_TYPE_FLAG_SET));

  g_value_init (&value, test_flagset_type);

  test_flags =
      GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE |
      GST_SEEK_FLAG_TRICKMODE_KEY_UNITS;
  test_mask =
      GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE |
      GST_SEEK_FLAG_TRICKMODE_NO_AUDIO;

  check_flagset_mask_serialisation (&value, test_flags, test_mask);
  /* Check serialisation works with the generic 'exact' flag */
  check_flagset_mask_serialisation (&value, test_flags,
      GST_FLAG_SET_MASK_EXACT);

  /* Check deserialisation of flagset in 'flags' form, without
   * the hex strings at the start */
  test_flags = GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE;
  test_mask = GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_TRICKMODE |
      GST_SEEK_FLAG_TRICKMODE_NO_AUDIO;
  string = g_strdup ("+flush+trickmode/trickmode-no-audio");

  fail_unless (gst_value_deserialize (&value, string),
      "could not deserialize %s", string);

  GST_DEBUG ("Deserialized %s to 0x%x:0x%x", string,
      gst_value_get_flagset_flags (&value),
      gst_value_get_flagset_mask (&value));

  fail_unless (gst_value_get_flagset_flags (&value) == test_flags,
      "resulting flags value is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_flags (&value), (test_flags & test_mask), string);

  fail_unless (gst_value_get_flagset_mask (&value) == test_mask,
      "resulting mask is 0x%u, not 0x%x, for string %s",
      gst_value_get_flagset_mask (&value), test_mask, string);

  g_free (string);
  g_value_unset (&value);

  /* Test that fixating don't-care fields works, using our
   * sub-type flagset for good measure  */
  g_value_init (&value, test_flagset_type);
  gst_value_set_flagset (&value, test_flags, test_mask);

  fail_unless (gst_value_fixate (&dest, &value));
  fail_unless (gst_value_get_flagset_flags (&dest) == test_flags);
  fail_unless (gst_value_get_flagset_mask (&dest) == GST_FLAG_SET_MASK_EXACT);

  g_value_unset (&value);

  /* Intersection tests */
  g_value_init (&value, GST_TYPE_FLAG_SET);
  g_value_init (&value2, test_flagset_type);

  /* We want Accurate, but not Snap-Before */
  gst_value_set_flagset (&value, GST_SEEK_FLAG_ACCURATE,
      GST_SEEK_FLAG_ACCURATE | GST_SEEK_FLAG_SNAP_BEFORE);

  /* This only cares that things are flushing */
  gst_value_set_flagset (&value2, GST_SEEK_FLAG_FLUSH, GST_SEEK_FLAG_FLUSH);

  test_flags = GST_SEEK_FLAG_ACCURATE | GST_SEEK_FLAG_FLUSH;
  test_mask =
      GST_SEEK_FLAG_ACCURATE | GST_SEEK_FLAG_FLUSH | GST_SEEK_FLAG_SNAP_BEFORE;

  /* GstFlagSet should always intersect with itself */
  g_value_unset (&dest);
  fail_unless (gst_value_can_intersect (&value, &value));
  fail_unless (gst_value_intersect (&dest, &value, &value));

  /* GstFlagSet subtype should intersect with itself */
  g_value_unset (&dest);
  fail_unless (gst_value_can_intersect (&value2, &value2));
  fail_unless (gst_value_intersect (&dest, &value2, &value2));

  /* Check we can intersect custom flagset subtype with flagset */
  g_value_unset (&dest);
  fail_unless (gst_value_can_intersect (&value2, &value));
  fail_unless (gst_value_intersect (&dest, &value2, &value));

  /* and in the other order */
  g_value_unset (&dest);
  fail_unless (gst_value_can_intersect (&value, &value2));
  fail_unless (gst_value_intersect (&dest, &value, &value2));

  fail_unless (gst_value_get_flagset_flags (&dest) == test_flags,
      "resulting flags value is 0x%u, not 0x%x",
      gst_value_get_flagset_flags (&dest), test_flags);

  fail_unless (gst_value_get_flagset_mask (&dest) == test_mask,
      "resulting mask is 0x%u, not 0x%x",
      gst_value_get_flagset_mask (&dest), test_mask);

  gst_value_set_flagset (&value,
      GST_SEEK_FLAG_ACCURATE, GST_SEEK_FLAG_ACCURATE);
  gst_value_set_flagset (&value2, GST_SEEK_FLAG_ACCURATE | GST_SEEK_FLAG_FLUSH,
      GST_SEEK_FLAG_ACCURATE | GST_SEEK_FLAG_SNAP_BEFORE | GST_SEEK_FLAG_FLUSH);
  /* Check that accurate alone is a subset of accurate+!snap_before+flush,
   * but not vice-versa */
  fail_unless (gst_value_is_subset (&value, &value2));
  fail_if (gst_value_is_subset (&value2, &value));

  g_value_unset (&dest);
  g_value_unset (&value);
  g_value_unset (&value2);

  /* Check that we reject flagset looking string that holds 64 bit integers. */
  g_value_init (&value, GST_TYPE_FLAG_SET);
  string = g_strdup ("AB24:0x0100000000000002");

  fail_if (gst_value_deserialize (&value, string),
      "matched something that isn't a flagset %s", string);

  g_free (string);
  g_value_unset (&value);
}

GST_END_TEST;


GST_START_TEST (test_string)
{
  const gchar *try[] = {
    "Dude",
    "Hi, I'm a string",
    "tüüüt!",
    "\"\""                      /* Empty string */
  };
  gchar *tmp;
  GValue v = { 0, };
  guint i;

  g_value_init (&v, G_TYPE_STRING);
  for (i = 0; i < G_N_ELEMENTS (try); i++) {
    g_value_set_string (&v, try[i]);
    tmp = gst_value_serialize (&v);
    fail_if (tmp == NULL, "couldn't serialize: %s\n", try[i]);
    fail_unless (gst_value_deserialize (&v, tmp),
        "couldn't deserialize: %s\n", tmp);
    g_free (tmp);

    fail_unless (g_str_equal (g_value_get_string (&v), try[i]),
        "\nserialized  : %s\ndeserialized: %s", try[i],
        g_value_get_string (&v));
  }
  /* NULL strings should not be serializable */
  g_value_set_string (&v, NULL);
  fail_unless (gst_value_serialize (&v) == NULL);
  g_value_unset (&v);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_string)
{
  struct
  {
    const gchar *from;
    const gchar *to;
  } tests[] = {
    {
        "\"foo\"", "foo"}, {
        "\"foo\\%\"", "foo%"}, {
        "\"0123456789_-+/:.\"", "0123456789_-+/:."}, {
        "\"Hello\\ World\"", "Hello World"}, {
        "\"Hello\\ World", "\"Hello\\ World"}, {
        "\"\\", "\"\\"}, {
        "\"\\0", "\"\\0"}, {
        "\"t\\303\\274t\"", "tüt"}, {
          /* utf8 octal sequence */
        "", ""},                /* empty strings */
    {
        "\"\"", ""}, {          /* quoted empty string -> empty string */
        "\" \"", " "}, {        /* allow spaces to be not escaped */
        "tüüt", "tüüt"},    /* allow special chars to be not escaped */
    /* Expected FAILURES: */
    {
        "\"\\0\"", NULL}, {     /* unfinished escaped character */
        "\"", NULL}, {          /* solitary quote */
        "\"\\380\"", NULL}, {   /* invalid octal sequence */
        "\"\\344\\204\\062\"", NULL}, {
          /* invalid utf8: wrong end byte */
        "\"\\344\\204\"", NULL} /* invalid utf8: wrong number of bytes */
  };
  guint i;
  GValue v = { 0, };

  g_value_init (&v, G_TYPE_STRING);
  for (i = 0; i < G_N_ELEMENTS (tests); i++) {
    if (gst_value_deserialize (&v, tests[i].from)) {
      fail_if (tests[i].to == NULL,
          "I got %s instead of a failure", g_value_get_string (&v));
      fail_unless (g_str_equal (g_value_get_string (&v), tests[i].to),
          "\nwanted: %s\ngot    : %s", tests[i].to, g_value_get_string (&v));
    } else {
      fail_if (tests[i].to != NULL, "failed, but wanted: %s", tests[i].to);
    }
  }
  g_value_unset (&v);
}

GST_END_TEST;

GST_START_TEST (test_value_compare)
{
  GValue value1 = { 0 };
  GValue value2 = { 0 };
  GValue tmp = { 0 };
  GstAllocationParams alloc_params = { 0 };

  g_value_init (&value1, G_TYPE_INT);
  g_value_set_int (&value1, 10);
  g_value_init (&value2, G_TYPE_INT);
  g_value_set_int (&value2, 20);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  g_value_init (&value1, G_TYPE_DOUBLE);
  g_value_set_double (&value1, 10);
  g_value_init (&value2, G_TYPE_DOUBLE);
  g_value_set_double (&value2, 20);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  g_value_init (&value1, G_TYPE_STRING);
  g_value_set_string (&value1, "a");
  g_value_init (&value2, G_TYPE_STRING);
  g_value_set_string (&value2, "b");
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  /* Test some NULL string comparisons */
  g_value_set_string (&value2, NULL);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value2, &value2) == GST_VALUE_EQUAL);

  g_value_unset (&value1);
  g_value_unset (&value2);

  /* comparing 2/3 with 3/4 */
  g_value_init (&value1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value1, 2, 3);
  g_value_init (&value2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value2, 3, 4);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* comparing -4/5 with 2/-3 */
  g_value_init (&value1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value1, -4, 5);
  g_value_init (&value2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value2, 2, -3);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* comparing 10/100 with 200/2000 */
  g_value_init (&value1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value1, 10, 100);
  g_value_init (&value2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value2, 200, 2000);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* comparing -4/5 with 2/-3 */
  g_value_init (&value1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value1, -4, 5);
  g_value_init (&value2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&value2, 2, -3);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_LESS_THAN);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_GREATER_THAN);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* Check that lists are equal regardless of order */
  g_value_init (&value1, GST_TYPE_LIST);
  g_value_init (&tmp, G_TYPE_INT);
  g_value_set_int (&tmp, 1);
  gst_value_list_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 2);
  gst_value_list_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 3);
  gst_value_list_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 4);
  gst_value_list_append_value (&value1, &tmp);

  g_value_init (&value2, GST_TYPE_LIST);
  g_value_set_int (&tmp, 4);
  gst_value_list_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 3);
  gst_value_list_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 2);
  gst_value_list_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 1);
  gst_value_list_append_value (&value2, &tmp);

  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "value lists with different order were not equal when they should be");
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL,
      "value lists with same order were not equal when they should be");
  fail_unless (gst_value_compare (&value2, &value2) == GST_VALUE_EQUAL,
      "value lists with same order were not equal when they should be");

  /* Carry over the lists to this next check: */
  /* Lists with different sizes are unequal */
  g_value_set_int (&tmp, 1);
  gst_value_list_append_value (&value2, &tmp);

  fail_if (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "Value lists with different size were equal when they shouldn't be");

  /* Carry over the lists to this next check: */
  /* Lists with same size but list1 contains one more element not in list2 */
  g_value_set_int (&tmp, 5);
  gst_value_list_append_value (&value1, &tmp);

  fail_if (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "Value lists with different elements were equal when they shouldn't be");
  fail_if (gst_value_compare (&value2, &value1) == GST_VALUE_EQUAL,
      "Value lists with different elements were equal when they shouldn't be");

  g_value_unset (&value1);
  g_value_unset (&value2);
  g_value_unset (&tmp);

  /* Arrays are only equal when in the same order */
  g_value_init (&value1, GST_TYPE_ARRAY);
  g_value_init (&tmp, G_TYPE_INT);
  g_value_set_int (&tmp, 1);
  gst_value_array_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 2);
  gst_value_array_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 3);
  gst_value_array_append_value (&value1, &tmp);
  g_value_set_int (&tmp, 4);
  gst_value_array_append_value (&value1, &tmp);

  g_value_init (&value2, GST_TYPE_ARRAY);
  g_value_set_int (&tmp, 4);
  gst_value_array_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 3);
  gst_value_array_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 2);
  gst_value_array_append_value (&value2, &tmp);
  g_value_set_int (&tmp, 1);
  gst_value_array_append_value (&value2, &tmp);

  fail_if (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "Value arrays with different order were equal when they shouldn't be");
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL,
      "Identical value arrays were not equal when they should be");
  fail_unless (gst_value_compare (&value2, &value2) == GST_VALUE_EQUAL,
      "Identical value arrays were not equal when they should be");

  /* Carry over the arrays to this next check: */
  /* Arrays with different sizes are unequal */
  g_value_unset (&value2);
  g_value_init (&value2, GST_TYPE_ARRAY);
  g_value_copy (&value1, &value2);

  g_value_set_int (&tmp, 1);
  gst_value_array_append_value (&value2, &tmp);

  fail_if (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "Value arrays with different size were equal when they shouldn't be");
  /* order should not matter */
  fail_if (gst_value_compare (&value2, &value1) == GST_VALUE_EQUAL,
      "Value arrays with different size were equal when they shouldn't be");

  g_value_unset (&value1);
  g_value_unset (&value2);
  g_value_unset (&tmp);

  g_value_init (&value1, G_TYPE_VALUE_ARRAY);
  g_value_init (&value2, G_TYPE_VALUE_ARRAY);

  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL,
      "Empty Value arrays aren't equals when they should");

  g_value_unset (&value1);
  g_value_unset (&value2);

  g_value_init (&value1, GST_TYPE_BITMASK);
  gst_value_set_bitmask (&value1, 0x123);
  g_value_init (&value2, GST_TYPE_BITMASK);
  gst_value_set_bitmask (&value2, 0x321);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value2, &value1) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* Check that we can compare objects */
  g_value_init (&value1, GST_TYPE_BIN);
  g_value_take_object (&value1, gst_bin_new (NULL));
  g_value_init (&value2, GST_TYPE_BIN);
  g_value_take_object (&value2, gst_bin_new (NULL));
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* Check that we can compare allocation params */
  g_value_init (&value1, GST_TYPE_ALLOCATION_PARAMS);
  g_value_set_boxed (&value1, &alloc_params);
  g_value_init (&value2, GST_TYPE_ALLOCATION_PARAMS);
  alloc_params.align = 1;
  g_value_set_boxed (&value2, &alloc_params);
  fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&value1, &value1) == GST_VALUE_EQUAL);
  g_value_unset (&value1);
  g_value_unset (&value2);

  /* Check that we can compare structure */
  {
    GstStructure *s = gst_structure_new_empty ("test");

    g_value_init (&value1, GST_TYPE_STRUCTURE);
    g_value_init (&value2, GST_TYPE_STRUCTURE);
    fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL);

    gst_value_set_structure (&value1, s);
    fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_UNORDERED);

    gst_value_set_structure (&value2, s);
    fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL);
    g_value_unset (&value2);

    GstStructure *s2 = gst_structure_copy (s);
    g_value_init (&value2, GST_TYPE_STRUCTURE);
    gst_value_take_structure (&value2, s2);
    fail_unless (gst_value_compare (&value1, &value2) == GST_VALUE_EQUAL);

    g_value_unset (&value1);
    g_value_unset (&value2);
    gst_structure_free (s);
  }
}

GST_END_TEST;

GST_START_TEST (test_value_intersect)
{
  GValue dest = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };
  GValue item = { 0 };
  gboolean ret;

  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 10);
  g_value_init (&src2, G_TYPE_INT);
  g_value_set_int (&src2, 20);
  ret = gst_value_intersect (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  g_value_init (&src1, G_TYPE_STRING);
  g_value_set_static_string (&src1, "YUY2");
  g_value_init (&src2, GST_TYPE_LIST);
  g_value_init (&item, G_TYPE_STRING);
  g_value_set_static_string (&item, "YUY2");
  gst_value_list_append_value (&src2, &item);
  g_value_set_static_string (&item, "I420");
  gst_value_list_append_value (&src2, &item);
  g_value_set_static_string (&item, "ABCD");
  gst_value_list_append_value (&src2, &item);

  fail_unless (gst_value_intersect (&dest, &src1, &src2));
  fail_unless (G_VALUE_HOLDS_STRING (&dest));
  fail_unless (g_str_equal (g_value_get_string (&dest), "YUY2"));

  g_value_unset (&src1);
  g_value_unset (&src2);
  g_value_unset (&dest);
}

GST_END_TEST;


GST_START_TEST (test_value_subtract_int)
{
  GValue dest = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };
  const GValue *tmp;
  gboolean ret;

  /*  int <-> int
   */
  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 10);
  g_value_init (&src2, G_TYPE_INT);
  g_value_set_int (&src2, 20);
  /* subtract as in sets, result is 10 */
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* same values, yields empty set */
  ret = gst_value_subtract (&dest, &src1, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  int <-> int_range
   */

  /* would yield an empty set */
  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 10);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 0, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a list of two ranges. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 0);
  fail_unless (gst_value_get_int_range_max (tmp) == 9);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 11);
  fail_unless (gst_value_get_int_range_max (tmp) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 1, empty set */
  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 10);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a new range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 11);
  fail_unless (gst_value_get_int_range_max (&dest) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 2, empty set */
  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 20);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a new range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 10);
  fail_unless (gst_value_get_int_range_max (&dest) == 19);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* case 3, valid set */
  g_value_init (&src1, G_TYPE_INT);
  g_value_set_int (&src1, 0);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_HOLDS_INT (&dest) == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* and the other way around, should keep the range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 10);
  fail_unless (gst_value_get_int_range_max (&dest) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  int_range <-> int_range
   */

  /* same range, empty set */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* non overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 30, 40);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 10);
  fail_unless (gst_value_get_int_range_max (&dest) == 20);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 30);
  fail_unless (gst_value_get_int_range_max (&dest) == 40);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* completely overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 10, 30);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 21);
  fail_unless (gst_value_get_int_range_max (&dest) == 30);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* partially overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 15, 30);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 10);
  fail_unless (gst_value_get_int_range_max (&dest) == 14);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);
  fail_unless (gst_value_get_int_range_min (&dest) == 21);
  fail_unless (gst_value_get_int_range_max (&dest) == 30);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole { int_range, int_range } */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 15, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 10);
  fail_unless (gst_value_get_int_range_max (tmp) == 14);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 21);
  fail_unless (gst_value_get_int_range_max (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int, int } */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 11, 29);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (G_VALUE_HOLDS_INT (tmp) == TRUE);
  fail_unless (g_value_get_int (tmp) == 10);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (G_VALUE_HOLDS_INT (tmp) == TRUE);
  fail_unless (g_value_get_int (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int, int_range } */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 11, 28);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (G_VALUE_HOLDS_INT (tmp) == TRUE);
  fail_unless (g_value_get_int (tmp) == 10);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 29);
  fail_unless (gst_value_get_int_range_max (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int_range, int } */
  g_value_init (&src1, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&src2, 12, 29);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int_range_min (tmp) == 10);
  fail_unless (gst_value_get_int_range_max (tmp) == 11);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (G_VALUE_HOLDS_INT (tmp) == TRUE);
  fail_unless (g_value_get_int (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);
}

GST_END_TEST;

GST_START_TEST (test_value_subtract_int64)
{
  GValue dest = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };
  const GValue *tmp;
  gboolean ret;

  /*  int64 <-> int64
   */
  g_value_init (&src1, G_TYPE_INT64);
  g_value_set_int64 (&src1, 10);
  g_value_init (&src2, G_TYPE_INT64);
  g_value_set_int64 (&src2, 20);
  /* subtract as in sets, result is 10 */
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* same values, yields empty set */
  ret = gst_value_subtract (&dest, &src1, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  int64 <-> int64_range
   */

  /* would yield an empty set */
  g_value_init (&src1, G_TYPE_INT64);
  g_value_set_int64 (&src1, 10);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 0, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a list of two ranges. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 0);
  fail_unless (gst_value_get_int64_range_max (tmp) == 9);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 11);
  fail_unless (gst_value_get_int64_range_max (tmp) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 1, empty set */
  g_value_init (&src1, G_TYPE_INT64);
  g_value_set_int64 (&src1, 10);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a new range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 11);
  fail_unless (gst_value_get_int64_range_max (&dest) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 2, empty set */
  g_value_init (&src1, G_TYPE_INT64);
  g_value_set_int64 (&src1, 20);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should create a new range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 10);
  fail_unless (gst_value_get_int64_range_max (&dest) == 19);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* case 3, valid set */
  g_value_init (&src1, G_TYPE_INT64);
  g_value_set_int64 (&src1, 0);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_HOLDS_INT64 (&dest) == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* and the other way around, should keep the range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 10);
  fail_unless (gst_value_get_int64_range_max (&dest) == 20);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  int64_range <-> int64_range
   */

  /* same range, empty set */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 10, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* non overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 30, 40);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 10);
  fail_unless (gst_value_get_int64_range_max (&dest) == 20);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 30);
  fail_unless (gst_value_get_int64_range_max (&dest) == 40);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* completely overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 10, 30);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 21);
  fail_unless (gst_value_get_int64_range_max (&dest) == 30);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* partially overlapping ranges */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 20);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 15, 30);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 10);
  fail_unless (gst_value_get_int64_range_max (&dest) == 14);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);
  fail_unless (gst_value_get_int64_range_min (&dest) == 21);
  fail_unless (gst_value_get_int64_range_max (&dest) == 30);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole { int64_range, int64_range } */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 15, 20);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 10);
  fail_unless (gst_value_get_int64_range_max (tmp) == 14);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 21);
  fail_unless (gst_value_get_int64_range_max (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int64, int64 } */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 11, 29);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (G_VALUE_HOLDS_INT64 (tmp) == TRUE);
  fail_unless (g_value_get_int64 (tmp) == 10);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (G_VALUE_HOLDS_INT64 (tmp) == TRUE);
  fail_unless (g_value_get_int64 (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int64, int64_range } */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 11, 28);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (G_VALUE_HOLDS_INT64 (tmp) == TRUE);
  fail_unless (g_value_get_int64 (tmp) == 10);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 29);
  fail_unless (gst_value_get_int64_range_max (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole, { int64_range, int64 } */
  g_value_init (&src1, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src1, 10, 30);
  g_value_init (&src2, GST_TYPE_INT64_RANGE);
  gst_value_set_int64_range (&src2, 12, 29);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_int64_range_min (tmp) == 10);
  fail_unless (gst_value_get_int64_range_max (tmp) == 11);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (G_VALUE_HOLDS_INT64 (tmp) == TRUE);
  fail_unless (g_value_get_int64 (tmp) == 30);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);
}

GST_END_TEST;

GST_START_TEST (test_value_subtract_double)
{
  GValue dest = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };
  const GValue *tmp;
  gboolean ret;

  /*  double <-> double
   */
  g_value_init (&src1, G_TYPE_DOUBLE);
  g_value_set_double (&src1, 10.0);
  g_value_init (&src2, G_TYPE_DOUBLE);
  g_value_set_double (&src2, 20.0);
  /* subtract as in sets, result is 10 */
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* same values, yields empty set */
  ret = gst_value_subtract (&dest, &src1, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  double <-> double_range
   */

  /* would yield an empty set */
  g_value_init (&src1, G_TYPE_DOUBLE);
  g_value_set_double (&src1, 10.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 0.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, we cannot create open ranges
   * so the result is the range again */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 0.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 20.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 1, empty set */
  g_value_init (&src1, G_TYPE_DOUBLE);
  g_value_set_double (&src1, 10.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should keep same range as
   * we don't have open ranges. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 10.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 20.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 2, empty set */
  g_value_init (&src1, G_TYPE_DOUBLE);
  g_value_set_double (&src1, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should keep same range as
   * we don't have open ranges. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 10.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 20.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* case 3, valid set */
  g_value_init (&src1, G_TYPE_DOUBLE);
  g_value_set_double (&src1, 0.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_HOLDS_DOUBLE (&dest) == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* and the other way around, should keep the range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 10.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 20.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  double_range <-> double_range
   */

  /* Check equality */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 15.0);
  /* They are not equal (higher bound is different */
  fail_if (gst_value_compare (&src1, &src2) == GST_VALUE_EQUAL);
  g_value_unset (&src1);
  /* They are not equal (lower bound is different */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 5.0, 15.0);
  fail_if (gst_value_compare (&src1, &src2) == GST_VALUE_EQUAL);
  g_value_unset (&src1);
  /* And finally check equality */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 15.0);
  fail_unless (gst_value_compare (&src1, &src2) == GST_VALUE_EQUAL);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* same range, empty set */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* non overlapping ranges */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 30.0, 40.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 10.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 20.0);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 30.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 40.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* completely overlapping ranges */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 10.0, 30.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 20.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 30.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* partially overlapping ranges */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 20.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 15.0, 30.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 10.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 15.0);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_DOUBLE_RANGE);
  fail_unless (gst_value_get_double_range_min (&dest) == 20.0);
  fail_unless (gst_value_get_double_range_max (&dest) == 30.0);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole { double_range, double_range } */
  g_value_init (&src1, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src1, 10.0, 30.0);
  g_value_init (&src2, GST_TYPE_DOUBLE_RANGE);
  gst_value_set_double_range (&src2, 15.0, 20.0);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_DOUBLE_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_double_range_min (tmp) == 10.0);
  fail_unless (gst_value_get_double_range_max (tmp) == 15.0);
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_DOUBLE_RANGE (tmp) == TRUE);
  fail_unless (gst_value_get_double_range_min (tmp) == 20.0);
  fail_unless (gst_value_get_double_range_max (tmp) == 30.0);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);
}

GST_END_TEST;

/* Test arithmetic subtraction of fractions */
GST_START_TEST (test_value_subtract_fraction)
{
  GValue result = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };

  /* Subtract 1/4 from 1/2 */
  g_value_init (&src1, GST_TYPE_FRACTION);
  g_value_init (&src2, GST_TYPE_FRACTION);
  g_value_init (&result, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 1, 2);
  gst_value_set_fraction (&src2, 1, 4);
  fail_unless (gst_value_fraction_subtract (&result, &src1, &src2) == TRUE);
  fail_unless (gst_value_get_fraction_numerator (&result) == 1);
  fail_unless (gst_value_get_fraction_denominator (&result) == 4);

  g_value_unset (&src1);
  g_value_unset (&src2);
  g_value_unset (&result);

  /* Subtract 1/12 from 7/8 */
  g_value_init (&src1, GST_TYPE_FRACTION);
  g_value_init (&src2, GST_TYPE_FRACTION);
  g_value_init (&result, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 7, 8);
  gst_value_set_fraction (&src2, 1, 12);
  fail_unless (gst_value_fraction_subtract (&result, &src1, &src2) == TRUE);
  fail_unless (gst_value_get_fraction_numerator (&result) == 19);
  fail_unless (gst_value_get_fraction_denominator (&result) == 24);

  g_value_unset (&src1);
  g_value_unset (&src2);
  g_value_unset (&result);

  /* Subtract 12/13 from 4/3 */
  g_value_init (&src1, GST_TYPE_FRACTION);
  g_value_init (&src2, GST_TYPE_FRACTION);
  g_value_init (&result, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 4, 3);
  gst_value_set_fraction (&src2, 12, 13);
  fail_unless (gst_value_fraction_subtract (&result, &src1, &src2) == TRUE);
  fail_unless (gst_value_get_fraction_numerator (&result) == 16);
  fail_unless (gst_value_get_fraction_denominator (&result) == 39);

  g_value_unset (&src1);
  g_value_unset (&src2);
  g_value_unset (&result);

  /* Subtract 1/12 from 7/8 */
}

GST_END_TEST;

/* Test set subtraction operations on fraction ranges */
GST_START_TEST (test_value_subtract_fraction_range)
{
  GValue dest = { 0 };
  GValue src1 = { 0 };
  GValue src2 = { 0 };
  GValue cmp = { 0 };
  const GValue *tmp;
  gboolean ret;

  /* Value for tests */
  g_value_init (&cmp, GST_TYPE_FRACTION);

  /*  fraction <-> fraction
   */
  g_value_init (&src1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 10, 1);
  g_value_init (&src2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src2, 20, 1);
  gst_value_set_fraction (&src1, 10, 1);

  /* subtract as in sets, result is 10 */
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* same values, yields empty set */
  ret = gst_value_subtract (&dest, &src1, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  fraction <-> fraction_range
   */

  /* would yield an empty set */
  g_value_init (&src1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 10, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 0, 1, 20, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, we cannot create open ranges
   * so the result is the range again */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 0, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* border case 1, empty set */
  g_value_init (&src1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 10, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 10, 1, 20, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);

  /* and the other way around, should keep same range as
   * we don't have open ranges. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 10, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* case 2, valid set */
  g_value_init (&src1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&src1, 0, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 10, 1, 20, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION);
  fail_unless (gst_value_compare (&dest, &src1) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* and the other way around, should keep the range. */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  fail_unless (gst_value_compare (&dest, &src2) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /*  fraction_range <-> fraction_range
   */

  /* same range, empty set */
  g_value_init (&src1, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src1, 10, 2, 20, 2);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 10, 2, 20, 2);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* non overlapping ranges */
  g_value_init (&src1, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src1, 10, 2, 10, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 30, 2, 40, 2);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 5, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 10, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);

  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 15, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* completely overlapping ranges */
  g_value_init (&src1, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src1, 10, 1, 20, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 10, 1, 30, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == FALSE);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 30, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* partially overlapping ranges */
  g_value_init (&src1, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src1, 10, 1, 20, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 15, 1, 30, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 10, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 15, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (&dest),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 30, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (&dest),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  g_value_unset (&src1);
  g_value_unset (&src2);

  /* create a hole { double_range, double_range } */
  g_value_init (&src1, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src1, 10, 1, 30, 1);
  g_value_init (&src2, GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction_range_full (&src2, 15, 1, 20, 1);
  ret = gst_value_subtract (&dest, &src1, &src2);
  fail_unless (ret == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_LIST);
  /* 1st list entry */
  tmp = gst_value_list_get_value (&dest, 0);
  fail_unless (GST_VALUE_HOLDS_FRACTION_RANGE (tmp) == TRUE);
  gst_value_set_fraction (&cmp, 10, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (tmp),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 15, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (tmp),
          &cmp) == GST_VALUE_EQUAL);
  /* 2nd list entry */
  tmp = gst_value_list_get_value (&dest, 1);
  fail_unless (GST_VALUE_HOLDS_FRACTION_RANGE (tmp) == TRUE);
  gst_value_set_fraction (&cmp, 20, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_min (tmp),
          &cmp) == GST_VALUE_EQUAL);
  gst_value_set_fraction (&cmp, 30, 1);
  fail_unless (gst_value_compare (gst_value_get_fraction_range_max (tmp),
          &cmp) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  /* the other way */
  ret = gst_value_subtract (&dest, &src2, &src1);
  fail_unless (ret == FALSE);
  g_value_unset (&src1);
  g_value_unset (&src2);

  g_value_unset (&cmp);
}

GST_END_TEST;

/* Test set subtraction operations on fraction lists */
GST_START_TEST (test_value_subtract_fraction_list)
{
  GValue list1 = { 0 };
  GValue list2 = { 0 };
  GValue val1 = { 0 };
  GValue val2 = { 0 };
  GValue tmp = { 0 };
  gboolean ret;

  g_value_init (&list1, GST_TYPE_LIST);
  g_value_init (&val1, GST_TYPE_FRACTION);
  gst_value_set_fraction (&val1, 15, 2);
  gst_value_list_append_value (&list1, &val1);
  g_value_init (&tmp, GST_TYPE_FRACTION);
  gst_value_set_fraction (&tmp, 5, 1);
  gst_value_list_append_value (&list1, &tmp);
  g_value_unset (&tmp);

  g_value_init (&list2, GST_TYPE_LIST);
  g_value_init (&val2, GST_TYPE_FRACTION);
  gst_value_set_fraction (&val2, 15, 1);
  gst_value_list_append_value (&list2, &val2);
  g_value_init (&tmp, GST_TYPE_FRACTION);
  gst_value_set_fraction (&tmp, 5, 1);
  gst_value_list_append_value (&list2, &tmp);
  g_value_unset (&tmp);

  /* should subtract all common elements */
  ret = gst_value_subtract (&tmp, &list1, &list2);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&tmp, &val1) == GST_VALUE_EQUAL);
  g_value_unset (&val1);
  g_value_unset (&tmp);

  ret = gst_value_subtract (&tmp, &list2, &list1);
  fail_unless (ret == TRUE);
  fail_unless (gst_value_compare (&tmp, &val2) == GST_VALUE_EQUAL);
  g_value_unset (&val2);
  g_value_unset (&tmp);

  g_value_unset (&list1);
  g_value_unset (&list2);
}

GST_END_TEST;

/* Test set subtraction operations on sets */
GST_START_TEST (test_value_subtract_sets)
{
  GValue set1 = { 0 };
  GValue set2 = { 0 };

  GValue val1 = { 0 };
  GValue val2 = { 0 };
  GValue val3 = { 0 };
  GValue val4 = { 0 };

  GValue res = { 0 };

  GValue expect_result = { 0 };


  /* Check (/uniquelist){1} - (/uniquelist){1} => (/uniquelist){} */
  g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val1, G_TYPE_INT);
  g_value_set_int (&val1, 2);
  gst_value_unique_list_append_value (&set1, &val1);

  g_value_init (&set2, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val2, G_TYPE_INT);
  g_value_set_int (&val2, 2);
  gst_value_unique_list_append_value (&set2, &val2);

  fail_if (gst_value_subtract (&res, &set1, &set2));

  g_value_unset (&set1);
  g_value_unset (&set2);
  g_value_unset (&val1);
  g_value_unset (&val2);
  g_value_unset (&res);

  /* Check (/uniquelist){2} - (/uniquelist){1} => (/uniquelist){2} */
  g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val1, G_TYPE_INT);
  g_value_set_int (&val1, 2);
  gst_value_unique_list_append_value (&set1, &val1);

  g_value_init (&set2, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val2, G_TYPE_INT);
  g_value_set_int (&val2, 1);
  gst_value_unique_list_append_value (&set2, &val2);

  fail_unless (gst_value_subtract (&res, &set1, &set2));

  g_value_init (&expect_result, GST_TYPE_UNIQUE_LIST);
  gst_value_unique_list_append_value (&expect_result, &val1);

  fail_unless (gst_value_compare (&res, &expect_result) == GST_VALUE_EQUAL);

  g_value_unset (&set1);
  g_value_unset (&set2);
  g_value_unset (&val1);
  g_value_unset (&val2);
  g_value_unset (&res);
  g_value_unset (&expect_result);


  /* Check (/uniquelist){1, 2} - (/uniquelist){2, 1} => (/uniquelist){} */
  g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val1, G_TYPE_INT);
  g_value_set_int (&val1, 1);
  gst_value_unique_list_append_value (&set1, &val1);
  g_value_init (&val2, G_TYPE_INT);
  g_value_set_int (&val2, 2);
  gst_value_unique_list_append_value (&set1, &val2);

  g_value_init (&set2, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val3, G_TYPE_INT);
  g_value_set_int (&val3, 2);
  gst_value_unique_list_append_value (&set2, &val3);
  g_value_init (&val4, G_TYPE_INT);
  g_value_set_int (&val4, 1);
  gst_value_unique_list_append_value (&set2, &val4);

  fail_if (gst_value_subtract (&res, &set1, &set2));

  g_value_unset (&set1);
  g_value_unset (&set2);
  g_value_unset (&val1);
  g_value_unset (&val2);
  g_value_unset (&val3);
  g_value_unset (&val4);
  g_value_unset (&res);

  /* Check (/uniquelist){1, 2} - (/uniquelist){1} => (/uniquelist){1, 2}.
   * A group that is only partially covered can not be written as a group, it
   * is kept as a whole. */
  g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val1, G_TYPE_INT);
  g_value_set_int (&val1, 1);
  gst_value_unique_list_append_value (&set1, &val1);
  g_value_init (&val2, G_TYPE_INT);
  g_value_set_int (&val2, 2);
  gst_value_unique_list_append_value (&set1, &val2);

  g_value_init (&set2, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val4, G_TYPE_INT);
  g_value_set_int (&val4, 1);
  gst_value_unique_list_append_value (&set2, &val4);

  fail_unless (gst_value_subtract (&res, &set1, &set2));

  g_value_init (&expect_result, GST_TYPE_UNIQUE_LIST);
  gst_value_unique_list_append_value (&expect_result, &val1);
  gst_value_unique_list_append_value (&expect_result, &val2);

  fail_unless (gst_value_compare (&res, &expect_result) == GST_VALUE_EQUAL);

  g_value_unset (&set1);
  g_value_unset (&set2);
  g_value_unset (&val1);
  g_value_unset (&val2);
  g_value_unset (&val4);
  g_value_unset (&res);
  g_value_unset (&expect_result);

}

GST_END_TEST;

/* Test gst_value_is_subset(set, superset) for general case.
 *
 * Special cases:
 *
 * | set type                 | superset type         |
 * |--------------------      | --------------------  |
 * | GST_TYPE_INT_RANGE       | GST_TYPE_INT_RANGE    |
 * | GST_TYPE_INT64_RANGE     | GST_TYPE_INT64_RANGE  |
 * | GST_TYPE_FLAG_SET        | GST_TYPE_FLAG_SET     |
 * | GST_TYPE_STRUCTURE       | GST_TYPE_STRUCTURE    |
 * | ANY                      | GST_TYPE_LIST         |
 * | GST_TYPE_LIST            | GST_TYPE_LIST         |
 * | ANY                      | GST_TYPE_CAPS         |
 * | GST_TYPE_ARRAY           | GST_TYPE_ARRAY        |
 * | GST_TYPE_UNIQUE_LIST             | GST_TYPE_UNIQUE_LIST          |
 *
 * Other cases are the general case and require a 'set' not to be equal to
 * a the superset to be considered a subset. (use strict subset definition)
 */
GST_START_TEST (test_value_is_subset_general_cases)
{
  GValue set = { 0 };
  GValue superset = { 0 };
  GValue v1 = { 0 };
  GValue v2 = { 0 };

  /* _is_subset for general cases is more specifically a strict subset test
   * https://en.wikipedia.org/wiki/Subset when applied to . Improper subset,
   * meaning set and and superset can't be equal, are not considered a subset.*/

  /* TEST: equality cases */

  g_value_init (&set, G_TYPE_INT);
  g_value_set_int (&set, 1);
  g_value_init (&superset, G_TYPE_INT);
  g_value_set_int (&superset, 1);

  /* For fixed value, equality is not a subset */
  fail_if (gst_value_is_subset (&set, &superset));
  g_value_unset (&set);
  g_value_unset (&superset);

  g_value_init (&set, G_TYPE_STRING);
  g_value_set_static_string (&set, "a");
  g_value_init (&superset, G_TYPE_STRING);
  g_value_set_static_string (&superset, "a");

  fail_if (gst_value_is_subset (&set, &superset));
  g_value_unset (&set);
  g_value_unset (&superset);

  g_value_init (&set, G_TYPE_DOUBLE);
  g_value_set_double (&set, 1.0);
  g_value_init (&superset, G_TYPE_DOUBLE);
  g_value_set_double (&set, 1.0);

  fail_if (gst_value_is_subset (&set, &superset));
  g_value_unset (&set);
  g_value_unset (&superset);

  /* TEST: testing between between different types */

  g_value_init (&set, G_TYPE_INT);
  g_value_set_int (&set, 1);
  g_value_init (&superset, G_TYPE_DOUBLE);
  g_value_set_double (&superset, 1.0);

  fail_if (gst_value_is_subset (&set, &superset));
  g_value_unset (&set);
  g_value_unset (&superset);

  /* TEST: between singleton value and array */

  /* set */
  g_value_init (&set, G_TYPE_INT);
  g_value_set_int (&set, 1);

  /* superset */
  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 1);
  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 2);
  g_value_init (&superset, GST_TYPE_ARRAY);
  gst_value_array_append_value (&superset, &v1);
  gst_value_array_append_value (&superset, &v2);

  fail_unless (gst_value_is_subset (&set, &superset));
  fail_if (gst_value_is_subset (&superset, &set));

  g_value_unset (&set);
  g_value_unset (&superset);
  g_value_unset (&v1);
  g_value_unset (&v2);
}

GST_END_TEST;

/* Test gst_value_is_subset on unfixed value. */
GST_START_TEST (test_value_is_subset_not_fixed)
{
  GValue set = { 0 };
  GValue not_subset1 = { 0 };
  GValue not_subset2 = { 0 };
  GValue superset = { 0 };
  GValue v1 = { 0 };
  GValue v2 = { 0 };
  GValue v3 = { 0 };
  GValue v4 = { 0 };
  GValue v5 = { 0 };
  GValue v6 = { 0 };

  /* TEST: between singleton value and list
   * candidate_set = 1
   * candidate_not_set = 2
   * candidate_superset = {1, 10, 100}
   * is_subset (1, {1, 10, 100}) => TRUE
   * is_subset (2, {1, 10, 100}) => FALSE
   * */

  /* set */
  g_value_init (&set, G_TYPE_INT);
  g_value_set_int (&set, 1);

  /* superset */
  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 1);

  g_value_init (&v3, G_TYPE_INT);
  g_value_set_int (&v3, 10);

  g_value_init (&v4, G_TYPE_INT);
  g_value_set_int (&v4, 100);

  g_value_init (&not_subset1, G_TYPE_INT);
  g_value_set_int (&not_subset1, 2);

  g_value_init (&superset, GST_TYPE_LIST);
  gst_value_list_append_value (&superset, &v2);
  gst_value_list_append_value (&superset, &v3);
  gst_value_list_append_value (&superset, &v4);

  /* Check positive */
  fail_unless (gst_value_is_subset (&set, &superset));

  /* Check false positive */
  fail_if (gst_value_is_subset (&not_subset1, &superset));

  g_value_unset (&set);
  g_value_unset (&superset);
  g_value_unset (&v2);
  g_value_unset (&v3);
  g_value_unset (&v4);
  g_value_unset (&not_subset1);

  /* TEST: between fixed value array and unfixed array
   * candidate_set = <1, 1000>
   * candidate_not_set_1 = <1, 2000>
   * candidate_not_set_2 = <0, 1000>
   * candidate_superset = <1, [1, 1000]>
   * is_subset (<1, 1000>, <1, [1, 1000]>) => TRUE
   * is_subset (<1, 2000>, <1, [1, 1000]>) => FALSE
   * is_subset (<0, 1000>, <1, [1, 1000]>) => FALSE
   */

  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 1);
  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 1000);
  g_value_init (&v3, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&v3, 1, 1000);
  g_value_init (&v4, G_TYPE_INT);
  g_value_set_int (&v4, 2000);
  g_value_init (&v5, G_TYPE_INT);
  g_value_set_int (&v5, 0);

  /* set = <1, 1000> */
  g_value_init (&set, GST_TYPE_ARRAY);
  gst_value_array_append_value (&set, &v1);
  gst_value_array_append_value (&set, &v2);

  /* not_subset1 = <1, 2000> */
  g_value_init (&not_subset1, GST_TYPE_ARRAY);
  gst_value_array_append_value (&not_subset1, &v1);
  gst_value_array_append_value (&not_subset1, &v4);

  /* not_subset2 = <0, 1000> */
  g_value_init (&not_subset2, GST_TYPE_ARRAY);
  gst_value_array_append_value (&not_subset2, &v5);
  gst_value_array_append_value (&not_subset2, &v2);

  /* superset */
  g_value_init (&superset, GST_TYPE_ARRAY);
  gst_value_array_append_value (&superset, &v1);
  gst_value_array_append_value (&superset, &v3);

  /* Check positive case */
  fail_unless (gst_value_is_subset (&set, &superset));

  /* Check false positives */
  fail_if (gst_value_is_subset (&not_subset1, &superset));
  fail_if (gst_value_is_subset (&not_subset2, &superset));

  g_value_unset (&set);
  g_value_unset (&not_subset1);
  g_value_unset (&not_subset2);
  g_value_unset (&superset);
  g_value_unset (&v1);
  g_value_unset (&v2);
  g_value_unset (&v3);
  g_value_unset (&v4);
  g_value_unset (&v5);

  /* TEST: between fixed and multi-unfixed
   * is_subset (<1, 10, 100>, <1, [8, 12], [20, 100]) => TRUE
   */
  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 1);

  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 10);

  g_value_init (&v3, G_TYPE_INT);
  g_value_set_int (&v3, 100);

  g_value_init (&v4, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&v4, 8, 12);

  g_value_init (&v5, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&v5, 20, 100);

  g_value_init (&v6, G_TYPE_INT);
  g_value_set_int (&v6, 13);

  g_value_init (&set, GST_TYPE_ARRAY);
  gst_value_array_append_value (&set, &v1);
  gst_value_array_append_value (&set, &v2);
  gst_value_array_append_value (&set, &v3);

  g_value_init (&not_subset1, GST_TYPE_ARRAY);
  gst_value_array_append_value (&not_subset1, &v1);
  gst_value_array_append_value (&not_subset1, &v6);
  gst_value_array_append_value (&not_subset1, &v3);

  g_value_init (&superset, GST_TYPE_ARRAY);
  gst_value_array_append_value (&superset, &v1);
  gst_value_array_append_value (&superset, &v4);
  gst_value_array_append_value (&superset, &v5);

  /* Check positive */
  fail_unless (gst_value_is_subset (&set, &superset));

  /* Check false positive */
  fail_if (gst_value_is_subset (&not_subset1, &superset));

  g_value_unset (&set);
  g_value_unset (&not_subset1);
  g_value_unset (&superset);
  g_value_unset (&v1);
  g_value_unset (&v2);
  g_value_unset (&v3);
  g_value_unset (&v4);
  g_value_unset (&v5);
  g_value_unset (&v6);


  /* TEST: unfixed , fixed
   * is_subset (<1, 1>, <[0, 100], [0, 100]>) => TRUE
   * is_subset (<[0, 100], [0, 100]>, <1, 1>) => FALSE
   */
  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 0);

  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 1);

  g_value_init (&v3, G_TYPE_INT);
  g_value_set_int (&v3, 100);

  g_value_init (&set, GST_TYPE_ARRAY);
  gst_value_array_append_value (&set, &v2);
  gst_value_array_append_value (&set, &v2);

  g_value_init (&v4, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&v4, 0, 100);

  g_value_init (&v5, GST_TYPE_INT_RANGE);
  gst_value_set_int_range (&v5, 50, 70);

  g_value_init (&superset, GST_TYPE_ARRAY);
  gst_value_array_append_value (&superset, &v4);
  gst_value_array_append_value (&superset, &v4);

  fail_unless (gst_value_is_subset (&set, &superset));
  fail_if (gst_value_is_subset (&superset, &set));

  g_value_unset (&set);

  /* TEST: is_subset (<1, [50, 70]>, <[0, 100], [0, 100]>) => TRUE
   * TEST: is_subset (<[0, 100], [0, 100]>, <1, [50, 70]> ) => FALSE
   */
  g_value_init (&set, GST_TYPE_ARRAY);
  gst_value_array_append_value (&set, &v2);
  gst_value_array_append_value (&set, &v5);

  fail_unless (gst_value_is_subset (&set, &superset));
  fail_if (gst_value_is_subset (&superset, &set));

  g_value_unset (&set);
  g_value_unset (&superset);
  g_value_unset (&v1);
  g_value_unset (&v2);
  g_value_unset (&v3);
  g_value_unset (&v4);
  g_value_unset (&v5);
}

GST_END_TEST;

/* Test gst_value_is_subset on fixed arrays. */
GST_START_TEST (test_value_is_subset_fixed_array)
{
  GValue set = { 0 };
  GValue superset = { 0 };
  GValue v1 = { 0 };
  GValue v2 = { 0 };
  GValue v3 = { 0 };
  GValue v4 = { 0 };

  /* TEST: between singleton value and fixed arrays
   * is_subset (1, <1, 10, 100>) => TRUE
   * */

  /* set */
  g_value_init (&set, G_TYPE_INT);
  g_value_set_int (&set, 1);

  /* superset */
  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 1);

  g_value_init (&v2, G_TYPE_INT);
  g_value_set_int (&v2, 10);

  g_value_init (&v3, G_TYPE_INT);
  g_value_set_int (&v3, 100);

  g_value_init (&v4, G_TYPE_INT);
  g_value_set_int (&v4, 2);

  g_value_init (&superset, GST_TYPE_ARRAY);
  gst_value_array_append_value (&superset, &v1);
  gst_value_array_append_value (&superset, &v2);
  gst_value_array_append_value (&superset, &v3);

  fail_unless (gst_value_is_subset (&set, &superset));

  /* Check false positive */
  fail_if (gst_value_is_subset (&v4, &superset));

  g_value_unset (&set);
  g_value_unset (&v1);
  g_value_unset (&v2);
  g_value_unset (&v3);
  g_value_unset (&v4);
  g_value_unset (&set);
  g_value_unset (&superset);

  /* TEST: equal fixed arrays (strict subset applies)
   * is_subset (<1, 1>, <1, 1>) => FALSE
   */
  g_value_init (&v1, G_TYPE_INT);
  g_value_set_int (&v1, 1);

  g_value_init (&set, GST_TYPE_ARRAY);
  g_value_init (&superset, GST_TYPE_ARRAY);

  gst_value_array_append_value (&set, &v1);
  gst_value_array_append_value (&set, &v1);

  gst_value_array_append_value (&superset, &v1);
  gst_value_array_append_value (&superset, &v1);

  /* set & superset are fixed => equality is not subset. */
  fail_if (gst_value_is_subset (&set, &superset));

  g_value_unset (&set);
  g_value_unset (&v1);
  g_value_unset (&set);
  g_value_unset (&superset);
}

GST_END_TEST;

static gboolean
check_array_is_subset (const gchar * set_str, const gchar * superset_str)
{
  GstStructure *set, *superset;
  gboolean ret;

  set = gst_structure_from_string (set_str, NULL);
  superset = gst_structure_from_string (superset_str, NULL);
  fail_unless (set != NULL);
  fail_unless (superset != NULL);

  ret = gst_value_is_subset (gst_structure_get_value (set, "a"),
      gst_structure_get_value (superset, "a"));

  gst_structure_free (set);
  gst_structure_free (superset);

  return ret;
}

/* Test gst_value_is_subset on arrays of equal and different lengths. */
GST_START_TEST (test_value_is_subset_array_length)
{
  GstCaps *set, *superset, *intersection;

  /* Non-fixed, different length */
  fail_if (check_array_is_subset ("s, a=(int)<<[1,32],265>>",
          "s, a=(int)<<[1,32],512>,<[1,32],265>>"));
  fail_if (check_array_is_subset ("s, a=(int)<[1,32]>",
          "s, a=(int)<[1,32],[1,32]>"));
  fail_if (check_array_is_subset ("s, a=(int)<[1,32],[1,32]>",
          "s, a=(int)<[1,32]>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,[1,10]>",
          "s, a=(int)<0,1,[1,10]>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,5>", "s, a=(int)<0,1,[1,10]>"));
  fail_if (check_array_is_subset ("s, a=(string)<{A}>",
          "s, a=(string)<{A},{A}>"));

  /* Fixed, different length */
  fail_if (check_array_is_subset ("s, a=(int)<<1,265>>",
          "s, a=(int)<<1,512>,<1,265>>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,2>", "s, a=(int)<0,1,2>"));
  fail_if (check_array_is_subset ("s, a=(int)<0,1,2>", "s, a=(int)<1,2>"));

  /* Non-fixed, equal length */
  fail_unless (check_array_is_subset ("s, a=(int)<<[1,32],265>>",
          "s, a=(int)<<[1,32],[1,1000]>>"));
  fail_if (check_array_is_subset ("s, a=(int)<<[1,32],[1,1000]>>",
          "s, a=(int)<<[1,32],265>>"));
  fail_unless (check_array_is_subset ("s, a=(int)<[1,32],[1,32]>",
          "s, a=(int)<[1,32],[1,32]>"));
  fail_unless (check_array_is_subset ("s, a=(string)<{A},{A}>",
          "s, a=(string)<{A},{A}>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,[1,10]>",
          "s, a=(int)<2,[1,10]>"));

  /* Fixed, equal length */
  fail_unless (check_array_is_subset ("s, a=(int)<1,5>",
          "s, a=(int)<1,[1,10]>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,2>", "s, a=(int)<1,2>"));
  fail_if (check_array_is_subset ("s, a=(int)<1,2>", "s, a=(int)<1,3>"));

  /* Reproducer from issue #5555: is_subset must agree with intersect */
  set = gst_caps_from_string ("x/y, d=(int)<<[1,32],265>>");
  superset = gst_caps_from_string ("x/y, d=(int)<<[1,32],512>,<[1,32],265>>");
  fail_unless (set != NULL);
  fail_unless (superset != NULL);
  intersection = gst_caps_intersect (set, superset);
  fail_unless (gst_caps_is_empty (intersection));
  fail_if (gst_caps_is_subset (set, superset));
  gst_caps_unref (intersection);
  gst_caps_unref (set);
  gst_caps_unref (superset);
}

GST_END_TEST;

typedef struct
{
  const gchar *a;
  const gchar *b;
  gboolean is_subset;
  gboolean intersects;
} UniqueListCase;

/* Check a pair of values against the expected is_subset and intersect
 * results, and that both agree with each other. A subset must always
 * intersect, and the intersection of a subset with its superset is the
 * subset itself. */
static void
check_unique_list_case (const UniqueListCase * test_case)
{
  GstStructure *a_struct, *b_struct;
  GValue intersection = G_VALUE_INIT;
  const GValue *a, *b;
  gchar *str;
  gboolean is_subset, can_intersect, intersects;

  str = g_strdup_printf ("s, v=%s", test_case->a);
  a_struct = gst_structure_from_string (str, NULL);
  g_free (str);
  str = g_strdup_printf ("s, v=%s", test_case->b);
  b_struct = gst_structure_from_string (str, NULL);
  g_free (str);
  fail_unless (a_struct != NULL, "Failed to parse %s", test_case->a);
  fail_unless (b_struct != NULL, "Failed to parse %s", test_case->b);

  a = gst_structure_get_value (a_struct, "v");
  b = gst_structure_get_value (b_struct, "v");

  is_subset = gst_value_is_subset (a, b);
  can_intersect = gst_value_intersect (NULL, a, b);
  intersects = gst_value_intersect (&intersection, a, b);

  fail_unless (can_intersect == intersects,
      "%s and %s: intersect %d without a result but %d with a result",
      test_case->a, test_case->b, can_intersect, intersects);
  fail_unless (is_subset == test_case->is_subset,
      "%s and %s: is_subset is %d, expected %d", test_case->a, test_case->b,
      is_subset, test_case->is_subset);
  fail_unless (intersects == test_case->intersects,
      "%s and %s: intersect is %d, expected %d", test_case->a, test_case->b,
      intersects, test_case->intersects);

  if (is_subset) {
    fail_unless (intersects, "%s is a subset of %s but they do not intersect",
        test_case->a, test_case->b);
    fail_unless (gst_value_compare (&intersection, a) == GST_VALUE_EQUAL,
        "%s is a subset of %s but the intersection is not %s", test_case->a,
        test_case->b, test_case->a);
  }

  if (G_IS_VALUE (&intersection))
    g_value_unset (&intersection);
  gst_structure_free (a_struct);
  gst_structure_free (b_struct);
}

/* Verify that is_subset and intersect agree for unique lists. Several
 * members of a list can not share the same member of the other list, and the
 * order of the members and their types (a range or a value) does not matter. */
GST_START_TEST (test_value_unique_list_subset_intersect_consistent)
{
  /* *INDENT-OFF* */
  static const UniqueListCase cases[] = {
    /* A fixed list inside a list of ranges, both ranges are usable */
    {"(/uniquelist){ (int)1, (int)2 }",
        "(/uniquelist){ (int)[0,5], (int)[0,5] }", TRUE, TRUE},
    /* Two members of A would need the same range of B */
    {"(/uniquelist){ (int)3, (int)4 }",
        "(/uniquelist){ (int)[0,5], (int)9 }", FALSE, FALSE},
    /* Same as above, the order of the members of B does not matter */
    {"(/uniquelist){ (int)3, (int)4 }",
        "(/uniquelist){ (int)9, (int)[0,5] }", FALSE, FALSE},
    {"(/uniquelist){ (int)[1,2], (int)[3,4] }",
        "(/uniquelist){ (int)[0,5], (int)[8,9] }", FALSE, FALSE},
    /* The first members fitting is not enough, pairing is complete */
    {"(/uniquelist){ (int)2, (int)[1,3] }",
        "(/uniquelist){ (int)[1,3], (int)[2,5] }", TRUE, TRUE},
    /* Each member of A is paired with a different member of B */
    {"(/uniquelist){ (int)[1,2], (int)[3,4] }",
        "(/uniquelist){ (int)[0,5], (int)[0,9] }", TRUE, TRUE},
    /* A pairing of members that only overlap exists too, it gives smaller
     * members than A. The intersection is still A */
    {"(/uniquelist){ (int)1, (int)[3,5], (int)[4,7] }",
        "(/uniquelist){ (int)[1,2], (int)[0,5], (int)[3,7] }", TRUE, TRUE},
  };
  /* *INDENT-ON* */
  guint i;

  for (i = 0; i < G_N_ELEMENTS (cases); i++)
    check_unique_list_case (&cases[i]);
}

GST_END_TEST;

/* Verify that a unique list of fixed members is a fixed value. It has no
 * proper subset and intersects with another fixed list only when they hold
 * the same members, whatever their order. */
GST_START_TEST (test_value_unique_list_fixed)
{
  /* *INDENT-OFF* */
  static const UniqueListCase cases[] = {
    /* Equal lists, equal fixed values are not a subset of each other */
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)2, (int)1 }",
        FALSE, TRUE},
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)3, (int)4 }",
        FALSE, FALSE},
    /* Sharing one member is not an intersection */
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)1, (int)3 }",
        FALSE, FALSE},
    {"(/uniquelist){ (int)1 }", "(/uniquelist){ (int)1, (int)2 }",
        FALSE, FALSE},
  };
  /* *INDENT-ON* */
  guint i;

  for (i = 0; i < G_N_ELEMENTS (cases); i++)
    check_unique_list_case (&cases[i]);
}

GST_END_TEST;

/* Verify that unique lists of different sizes, and a value against a unique
 * list, never intersect and are never a subset of each other. */
GST_START_TEST (test_value_unique_list_exact_group)
{
  /* *INDENT-OFF* */
  static const UniqueListCase cases[] = {
    {"(/uniquelist){ (int)1 }", "(/uniquelist){ (int)1, (int)2 }",
        FALSE, FALSE},
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)1 }",
        FALSE, FALSE},
    {"(/uniquelist){ (int)[0,5] }", "(/uniquelist){ (int)[0,5], (int)[7,9] }",
        FALSE, FALSE},
    {"(/uniquelist){ (int)[0,5], (int)[7,9] }", "(/uniquelist){ (int)[0,5] }",
        FALSE, FALSE},
    {"(int)1", "(/uniquelist){ (int)1 }", FALSE, FALSE},
    {"(/uniquelist){ (int)1 }", "(int)1", FALSE, FALSE},
    {"(int)1", "(/uniquelist){ (int)[0,5] }", FALSE, FALSE},
  };
  /* *INDENT-ON* */
  guint i;

  for (i = 0; i < G_N_ELEMENTS (cases); i++)
    check_unique_list_case (&cases[i]);
}

GST_END_TEST;

/* Parse @str as a value. The value is owned by the returned structure. */
static const GValue *
unique_list_test_value (const gchar * str, GstStructure ** holder)
{
  gchar *full = g_strdup_printf ("s, v=%s", str);

  *holder = gst_structure_from_string (full, NULL);
  g_free (full);
  fail_unless (*holder != NULL, "Failed to parse %s", str);

  return gst_structure_get_value (*holder, "v");
}

/* Verify that a unique list is not equal to its only member, that the order of
 * its members does not matter, and that the hash follows the comparison. */
GST_START_TEST (test_value_unique_list_compare_hash)
{
  GstStructure *s1, *s2, *s3;
  const GValue *group, *value, *same_group;
  guint hash_group, hash_value, hash_same_group;

  group = unique_list_test_value ("(/uniquelist){ (int)1 }", &s1);
  value = unique_list_test_value ("(int)1", &s2);

  fail_if (gst_value_compare (group, value) == GST_VALUE_EQUAL);
  fail_if (gst_value_compare (value, group) == GST_VALUE_EQUAL);
  fail_unless (gst_value_hash (group, &hash_group));
  fail_unless (gst_value_hash (value, &hash_value));
  fail_unless (hash_group != hash_value);

  gst_structure_free (s1);
  gst_structure_free (s2);

  group = unique_list_test_value ("(/uniquelist){ (int)1, (int)2 }", &s1);
  same_group = unique_list_test_value ("(/uniquelist){ (int)2, (int)1 }", &s3);

  fail_unless (gst_value_compare (group, same_group) == GST_VALUE_EQUAL);
  fail_unless (gst_value_hash (group, &hash_group));
  fail_unless (gst_value_hash (same_group, &hash_same_group));
  fail_unless_equals_int (hash_group, hash_same_group);

  gst_structure_free (s1);
  gst_structure_free (s3);
}

GST_END_TEST;

/* Verify that fixating a unique list never gives a value twice. */
GST_START_TEST (test_value_unique_list_fixate)
{
  GstStructure *s1, *s2, *s3;
  const GValue *group, *expected;
  GValue fixated = G_VALUE_INIT;

  /* Two distinct values are kept */
  group = unique_list_test_value ("(/uniquelist){ (int)[1,5], (int)[3,9] }",
      &s1);
  expected = unique_list_test_value ("(/uniquelist){ (int)1, (int)3 }", &s2);

  fail_unless (gst_value_fixate (&fixated, group));
  fail_unless (gst_value_is_fixed (&fixated));
  fail_unless (gst_value_compare (&fixated, expected) == GST_VALUE_EQUAL);

  g_value_unset (&fixated);
  gst_structure_free (s1);
  gst_structure_free (s2);

  /* The range fixates to the value that is already in the list */
  group = unique_list_test_value ("(/uniquelist){ (int)1, (int)[1,5] }", &s1);
  expected = unique_list_test_value ("(/uniquelist){ (int)1 }", &s3);

  fail_unless (gst_value_fixate (&fixated, group));
  fail_unless (gst_value_is_fixed (&fixated));
  fail_unless_equals_int (gst_value_unique_list_get_size (&fixated), 1);
  fail_unless (gst_value_compare (&fixated, expected) == GST_VALUE_EQUAL);

  g_value_unset (&fixated);
  gst_structure_free (s1);
  gst_structure_free (s3);
}

GST_END_TEST;

/* Verify the subtraction of unique lists. A group that is covered, member for
 * member, leaves nothing. a group that is not covered, or only partially, is
 * kept as a whole. a value on its own is not part of a group. */
GST_START_TEST (test_value_unique_list_subtract)
{
  /* *INDENT-OFF* */
  static const struct
  {
    const gchar *minuend;
    const gchar *subtrahend;
    const gchar *expected;
  } cases[] = {
    /* Covered, whatever the order of the members */
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)2, (int)1 }",
        NULL},
    {"(/uniquelist){ (int)1, (int)2 }",
        "(/uniquelist){ (int)[0,5], (int)[0,5] }", NULL},
    /* Disjoint */
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)7, (int)8 }",
        "(/uniquelist){ (int)1, (int)2 }"},
    /* Partial overlap, and a smaller or bigger group */
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)1, (int)3 }",
        "(/uniquelist){ (int)1, (int)2 }"},
    {"(/uniquelist){ (int)1, (int)2 }", "(/uniquelist){ (int)1 }",
        "(/uniquelist){ (int)1, (int)2 }"},
    {"(/uniquelist){ (int)1 }", "(/uniquelist){ (int)1, (int)2 }",
        "(/uniquelist){ (int)1 }"},
    /* A value on its own */
    {"(/uniquelist){ (int)1 }", "(int)1", "(/uniquelist){ (int)1 }"},
    {"(int)1", "(/uniquelist){ (int)1 }", "(int)1"},
  };
  /* *INDENT-ON* */
  guint i;

  for (i = 0; i < G_N_ELEMENTS (cases); i++) {
    GstStructure *s1, *s2, *s3 = NULL;
    const GValue *minuend, *subtrahend, *expected = NULL;
    GValue result = G_VALUE_INIT;
    gboolean left;

    minuend = unique_list_test_value (cases[i].minuend, &s1);
    subtrahend = unique_list_test_value (cases[i].subtrahend, &s2);
    if (cases[i].expected)
      expected = unique_list_test_value (cases[i].expected, &s3);

    left = gst_value_subtract (&result, minuend, subtrahend);
    fail_unless (left == (expected != NULL), "%s - %s: left is %d",
        cases[i].minuend, cases[i].subtrahend, left);
    fail_unless (gst_value_subtract (NULL, minuend, subtrahend) == left);

    if (left) {
      fail_unless (gst_value_compare (&result, expected) == GST_VALUE_EQUAL,
          "%s - %s is not %s", cases[i].minuend, cases[i].subtrahend,
          cases[i].expected);
      g_value_unset (&result);
    }

    gst_structure_free (s1);
    gst_structure_free (s2);
    if (s3)
      gst_structure_free (s3);
  }
}

GST_END_TEST;

/* Test gst_value_is_subset on fixed arrays. */
GST_START_TEST (test_value_set_concat)
{
  {
    /* Check that concatenating a set and a value already contained in the set
     * has no effect */

    GValue set1 = { 0 };
    GValue val = { 0 };
    GValue res = { 0 };
    gchar str[] = "(int/uniquelist){1, 2, 3}";

    g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
    g_value_init (&val, G_TYPE_INT);
    g_value_set_int (&val, 1);
    gst_value_deserialize (&set1, str);
    gst_value_unique_list_concat (&res, &set1, &val);
    fail_unless (gst_value_compare (&res, &set1) == GST_VALUE_EQUAL);
    g_value_unset (&set1);
    g_value_unset (&val);
    g_value_unset (&res);
  }

  {
    /* Check that concatenating a value and a set that already contain in the set
     * has no effect. */

    GValue set1 = { 0 };
    GValue val = { 0 };
    GValue res = { 0 };
    gchar str[] = "(int/uniquelist){1, 2, 3}";

    g_value_init (&set1, GST_TYPE_UNIQUE_LIST);
    g_value_init (&val, G_TYPE_INT);
    g_value_set_int (&val, 1);
    gst_value_deserialize (&set1, str);
    gst_value_unique_list_concat (&res, &val, &set1);
    fail_unless (gst_value_compare (&res, &set1) == GST_VALUE_EQUAL);
    g_value_unset (&set1);
    g_value_unset (&val);
    g_value_unset (&res);
  }

  {
    /* Check that concatenating a set  and a value not contained in the set has
     * result in a set that has all values */

    GValue val1 = { 0 };
    GValue val2 = { 0 };
    GValue res = { 0 };
    GValue valexp = { 0 };
    gchar val1_str[] = "(int/uniquelist){1, 2, 3}";
    gchar valexp_str[] = "(int/uniquelist){1, 2, 3, 4}";

    g_value_init (&val1, GST_TYPE_UNIQUE_LIST);
    g_value_init (&val2, G_TYPE_INT);
    g_value_set_int (&val2, 4);
    gst_value_deserialize (&val1, val1_str);
    gst_value_unique_list_concat (&res, &val1, &val2);
    fail_unless (gst_value_unique_list_get_size (&res) == 4);

    g_value_init (&valexp, GST_TYPE_UNIQUE_LIST);
    gst_value_deserialize (&valexp, valexp_str);
    fail_unless (gst_value_compare (&res, &valexp) == GST_VALUE_EQUAL);

    g_value_unset (&val1);
    g_value_unset (&val2);
    g_value_unset (&res);
    g_value_unset (&valexp);
  }

  {
    /* Check that concatenating a set  and a value not contained in the set has
     * result in a set that has all values */

    GValue res = { 0 };

    GValue val1 = { 0 };
    gchar val1_str[] = "(int/uniquelist){1, 2, 3}";

    GValue val2 = { 0 };
    gchar val2_str[] = "(int/uniquelist){2, 3, 4}";

    GValue valexp = { 0 };
    gchar valexp_str[] = "(int/uniquelist){1, 2, 3, 4}";

    g_value_init (&val1, GST_TYPE_UNIQUE_LIST);
    g_value_init (&val2, GST_TYPE_UNIQUE_LIST);
    gst_value_deserialize (&val1, val1_str);
    gst_value_deserialize (&val2, val2_str);

    gst_value_unique_list_concat (&res, &val1, &val2);

    g_value_init (&valexp, GST_TYPE_UNIQUE_LIST);
    gst_value_deserialize (&valexp, valexp_str);
    fail_unless (gst_value_compare (&res, &valexp) == GST_VALUE_EQUAL);

    g_value_unset (&val1);
    g_value_unset (&val2);
    g_value_unset (&res);
    g_value_unset (&valexp);
  }

  {
    /* Check that concatenating a set  and a value not contained in the set has
     * result in a set that has all values */

    GValue res = { 0 };

    GValue val1 = { 0 };
    gchar val1_str[] = "(int/uniquelist){1, 2, 3}";

    GValue val2 = { 0 };
    gchar val2_str[] = "(int/uniquelist){2, 4, 1}";

    GValue valexp = { 0 };
    gchar valexp_str[] = "(int/uniquelist){1, 2, 3, 4}";

    g_value_init (&val1, GST_TYPE_UNIQUE_LIST);
    g_value_init (&val2, GST_TYPE_UNIQUE_LIST);
    gst_value_deserialize (&val1, val1_str);
    gst_value_deserialize (&val2, val2_str);

    gst_value_unique_list_concat (&res, &val1, &val2);

    g_value_init (&valexp, GST_TYPE_UNIQUE_LIST);
    gst_value_deserialize (&valexp, valexp_str);
    fail_unless (gst_value_compare (&res, &valexp) == GST_VALUE_EQUAL);

    g_value_unset (&val1);
    g_value_unset (&val2);
    g_value_unset (&res);
    g_value_unset (&valexp);
  }

}

GST_END_TEST;

GST_START_TEST (test_value_union_on_set)
{
  /* Check union of two set. A set is a group, the union of two groups is the
   * list of the two groups and not a bigger group. */

  GValue res = { 0 };

  GValue val1 = { 0 };
  gchar val1_str[] = "(int/uniquelist){1, 2, 3}";

  GValue val2 = { 0 };
  gchar val2_str[] = "(int/uniquelist){2, 4, 1}";

  g_value_init (&val1, GST_TYPE_UNIQUE_LIST);
  g_value_init (&val2, GST_TYPE_UNIQUE_LIST);
  gst_value_deserialize (&val1, val1_str);
  gst_value_deserialize (&val2, val2_str);

  fail_unless (gst_value_union (&res, &val1, &val2));

  fail_unless (GST_VALUE_HOLDS_LIST (&res));
  fail_unless_equals_int (gst_value_list_get_size (&res), 2);
  fail_unless (gst_value_compare (gst_value_list_get_value (&res, 0),
          &val1) == GST_VALUE_EQUAL);
  fail_unless (gst_value_compare (gst_value_list_get_value (&res, 1),
          &val2) == GST_VALUE_EQUAL);

  g_value_unset (&val1);
  g_value_unset (&val2);
  g_value_unset (&res);

}

GST_END_TEST;


GST_START_TEST (test_date)
{
  GstStructure *s;
  GDate *date, *date2;
  gchar *str;

  date = g_date_new_dmy (22, 9, 2005);

  s = gst_structure_new ("media/x-type", "SOME_DATE_TAG", G_TYPE_DATE,
      date, NULL);

  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TAG", G_TYPE_DATE));
  fail_unless (gst_structure_get_date (s, "SOME_DATE_TAG", &date2));
  fail_unless (date2 != NULL);
  fail_unless (g_date_valid (date2));
  fail_unless (g_date_compare (date, date2) == 0);

  g_date_free (date);
  g_date_free (date2);
  date = NULL;
  date2 = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless (g_str_equal (str,
          "media/x-type, SOME_DATE_TAG=(date)2005-09-22;"));

  s = gst_structure_from_string (str, NULL);
  g_free (str);
  str = NULL;

  fail_unless (s != NULL);
  fail_unless (gst_structure_has_name (s, "media/x-type"));
  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TAG", G_TYPE_DATE));
  fail_unless (gst_structure_get_date (s, "SOME_DATE_TAG", &date));
  fail_unless (date != NULL);
  fail_unless (g_date_valid (date));
  fail_unless (g_date_get_day (date) == 22);
  fail_unless (g_date_get_month (date) == 9);
  fail_unless (g_date_get_year (date) == 2005);
  g_date_free (date);
  date = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless (g_str_equal (str,
          "media/x-type, SOME_DATE_TAG=(date)2005-09-22;"));
  g_free (str);
  str = NULL;
}

GST_END_TEST;

static gboolean
date_time_equal (GstDateTime * a, GstDateTime * b)
{
  if (gst_date_time_get_year (a) != gst_date_time_get_year (b) ||
      gst_date_time_get_month (a) != gst_date_time_get_month (b) ||
      gst_date_time_get_day (a) != gst_date_time_get_day (b))
    return FALSE;

  if (gst_date_time_get_hour (a) != gst_date_time_get_hour (b) ||
      gst_date_time_get_minute (a) != gst_date_time_get_minute (b) ||
      gst_date_time_get_second (a) != gst_date_time_get_second (b) ||
      gst_date_time_get_microsecond (a) != gst_date_time_get_microsecond (b))
    return FALSE;

  if (gst_date_time_get_time_zone_offset (a) !=
      gst_date_time_get_time_zone_offset (b))
    return FALSE;

  return TRUE;
}

GST_START_TEST (test_date_time)
{
  GstStructure *s;
  GstDateTime *datetime, *datetime2;
  GValue val = { 0, };
  gchar *str;

  /* utc timezone */
  datetime = gst_date_time_new (0, 2010, 6, 23, 7, 40, 10);

  s = gst_structure_new ("media/x-type", "SOME_DATE_TIME_TAG",
      GST_TYPE_DATE_TIME, datetime, NULL);

  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime2));
  fail_unless (datetime2 != NULL);
  fail_unless (date_time_equal (datetime, datetime2));

  gst_date_time_unref (datetime);
  gst_date_time_unref (datetime2);
  datetime = NULL;
  datetime2 = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10Z;");

  s = gst_structure_from_string (str, NULL);
  g_free (str);
  str = NULL;

  fail_unless (s != NULL);
  fail_unless (gst_structure_has_name (s, "media/x-type"));
  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime));
  fail_unless (datetime != NULL);
  fail_unless (gst_date_time_get_year (datetime) == 2010);
  fail_unless (gst_date_time_get_month (datetime) == 6);
  fail_unless (gst_date_time_get_day (datetime) == 23);
  fail_unless (gst_date_time_get_hour (datetime) == 7);
  fail_unless (gst_date_time_get_minute (datetime) == 40);
  fail_unless (gst_date_time_get_second (datetime) == 10);
  fail_unless (gst_date_time_get_microsecond (datetime) == 0);
  fail_unless (gst_date_time_get_time_zone_offset (datetime) == 0);
  gst_date_time_unref (datetime);
  datetime = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10Z;");
  g_free (str);
  str = NULL;

  /* with timezone */
  datetime = gst_date_time_new (-3.0, 2010, 6, 23, 7, 40, 10.000001);

  s = gst_structure_new ("media/x-type", "SOME_DATE_TIME_TAG",
      GST_TYPE_DATE_TIME, datetime, NULL);

  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime2));
  fail_unless (datetime2 != NULL);
  fail_unless (date_time_equal (datetime, datetime2));

  gst_date_time_unref (datetime);
  gst_date_time_unref (datetime2);
  datetime = NULL;
  datetime2 = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10.000001-0300;");

  s = gst_structure_from_string (str, NULL);
  g_free (str);
  str = NULL;

  fail_unless (s != NULL);
  fail_unless (gst_structure_has_name (s, "media/x-type"));
  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime));
  fail_unless (datetime != NULL);
  fail_unless (gst_date_time_get_year (datetime) == 2010);
  fail_unless (gst_date_time_get_month (datetime) == 6);
  fail_unless (gst_date_time_get_day (datetime) == 23);
  fail_unless (gst_date_time_get_hour (datetime) == 7);
  fail_unless (gst_date_time_get_minute (datetime) == 40);
  fail_unless (gst_date_time_get_second (datetime) == 10);
  fail_unless (gst_date_time_get_microsecond (datetime) == 1);
  fail_unless (gst_date_time_get_time_zone_offset (datetime) == -3);
  gst_date_time_unref (datetime);
  datetime = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;
  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10.000001-0300;");

  g_free (str);
  str = NULL;

  /* with positive timezone */
  datetime = gst_date_time_new (2.0, 2010, 6, 23, 7, 40, 10.000001);

  s = gst_structure_new ("media/x-type", "SOME_DATE_TIME_TAG",
      GST_TYPE_DATE_TIME, datetime, NULL);

  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime2));
  fail_unless (datetime2 != NULL);
  fail_unless (date_time_equal (datetime, datetime2));

  gst_date_time_unref (datetime);
  gst_date_time_unref (datetime2);
  datetime = NULL;
  datetime2 = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;

  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10.000001+0200;");

  s = gst_structure_from_string (str, NULL);
  g_free (str);
  str = NULL;

  fail_unless (s != NULL);
  fail_unless (gst_structure_has_name (s, "media/x-type"));
  fail_unless (gst_structure_has_field_typed (s, "SOME_DATE_TIME_TAG",
          GST_TYPE_DATE_TIME));
  fail_unless (gst_structure_get_date_time (s, "SOME_DATE_TIME_TAG",
          &datetime));
  fail_unless (datetime != NULL);
  fail_unless (gst_date_time_get_year (datetime) == 2010);
  fail_unless (gst_date_time_get_month (datetime) == 6);
  fail_unless (gst_date_time_get_day (datetime) == 23);
  fail_unless (gst_date_time_get_hour (datetime) == 7);
  fail_unless (gst_date_time_get_minute (datetime) == 40);
  fail_unless (gst_date_time_get_second (datetime) == 10);
  fail_unless (gst_date_time_get_microsecond (datetime) == 1);
  fail_unless (gst_date_time_get_time_zone_offset (datetime) == 2);
  gst_date_time_unref (datetime);
  datetime = NULL;

  str = gst_structure_to_string (s);
  gst_structure_free (s);
  s = NULL;
  fail_unless_equals_string (str,
      "media/x-type, SOME_DATE_TIME_TAG=(datetime)2010-06-23T07:40:10.000001+0200;");

  g_free (str);
  str = NULL;

  /* test partial dates */
  datetime = gst_date_time_new (0.0, 2010, -1, -1, -1, -1, -1.0);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "2010");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (gst_date_time_has_month (datetime));
  fail_if (gst_date_time_has_day (datetime));
  fail_if (gst_date_time_has_time (datetime));
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (0.0, 2010, 9, -1, -1, -1, -1.0);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "2010-09");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (gst_date_time_has_day (datetime));
  fail_if (gst_date_time_has_time (datetime));
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (0.0, 1983, 11, 30, -1, -1, -1.0);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "1983-11-30");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (!gst_date_time_has_day (datetime));
  fail_if (gst_date_time_has_time (datetime));
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (0.0, 1983, 11, 30, 3, 52, -1.0);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "1983-11-30T03:52Z");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (!gst_date_time_has_day (datetime));
  fail_if (!gst_date_time_has_time (datetime));
  fail_if (gst_date_time_has_second (datetime));
  fail_unless_equals_float (gst_date_time_get_time_zone_offset (datetime), 0.0);
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (-4.5, 1983, 11, 30, 3, 52, -1.0);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "1983-11-30T03:52-0430");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (!gst_date_time_has_day (datetime));
  fail_if (!gst_date_time_has_time (datetime));
  fail_if (gst_date_time_has_second (datetime));
  fail_unless_equals_float (gst_date_time_get_time_zone_offset (datetime),
      -4.5);
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (4.5, 1983, 11, 30, 14, 52, 9);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "1983-11-30T14:52:09+0430");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (!gst_date_time_has_day (datetime));
  fail_if (!gst_date_time_has_time (datetime));
  fail_if (!gst_date_time_has_second (datetime));
  fail_unless_equals_float (gst_date_time_get_time_zone_offset (datetime), 4.5);
  g_value_unset (&val);
  g_free (str);

  datetime = gst_date_time_new (-4.5, 1983, 11, 30, 14, 52, 9.702);
  g_value_init (&val, GST_TYPE_DATE_TIME);
  g_value_take_boxed (&val, datetime);
  str = gst_value_serialize (&val);
  g_value_reset (&val);
  fail_unless_equals_string (str, "1983-11-30T14:52:09.702-0430");
  fail_unless (gst_value_deserialize (&val, str));
  datetime = g_value_get_boxed (&val);
  fail_if (!gst_date_time_has_year (datetime));
  fail_if (!gst_date_time_has_month (datetime));
  fail_if (!gst_date_time_has_day (datetime));
  fail_if (!gst_date_time_has_time (datetime));
  fail_if (!gst_date_time_has_second (datetime));
  fail_unless_equals_float (gst_date_time_get_time_zone_offset (datetime),
      -4.5);
  g_value_unset (&val);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_fraction_range)
{
  GValue range = { 0, };
  GValue start = { 0, };
  GValue end = { 0, };
  GValue src = { 0, };
  GValue dest = { 0, };
  GValue range2 = { 0, };

  g_value_init (&range, GST_TYPE_FRACTION_RANGE);
  g_value_init (&range2, GST_TYPE_FRACTION_RANGE);
  g_value_init (&start, GST_TYPE_FRACTION);
  g_value_init (&end, GST_TYPE_FRACTION);
  g_value_init (&src, GST_TYPE_FRACTION);

  gst_value_set_fraction (&src, 1, 2);

  /* Check that a intersection of fraction & range = fraction */
  gst_value_set_fraction (&start, 1, 4);
  gst_value_set_fraction (&end, 2, 3);
  gst_value_set_fraction_range (&range, &start, &end);

  fail_unless (gst_value_intersect (&dest, &src, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION);
  fail_unless (gst_value_compare (&dest, &src) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* Check that union of fraction + range = range */
  fail_unless (gst_value_union (&dest, &src, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  fail_unless (gst_value_compare (&dest, &range) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* Check that union of fraction that is not in the range fails */
  gst_value_set_fraction (&src, 1, 20);
  fail_unless (gst_value_union (&dest, &src, &range) == FALSE);
  g_value_unset (&dest);

  /* Check that a intersection selects the overlapping range */
  gst_value_set_fraction (&start, 1, 3);
  gst_value_set_fraction (&end, 2, 3);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  fail_unless (gst_value_compare (&dest, &range2) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* Fully enclosed union: [1/4, 2/3] ∪ [1/3, 2/3] = [1/4, 2/3] */
  fail_unless (gst_value_union (&dest, &range, &range2) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  fail_unless (gst_value_compare (&dest, &range) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  /* Same, but swapped args */
  fail_unless (gst_value_union (&dest, &range2, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  fail_unless (gst_value_compare (&dest, &range) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* Extend union: [1/5, 1/2] ∪ [1/3, 2/3] = [1/5, 2/3] */
  gst_value_set_fraction (&start, 1, 5);
  gst_value_set_fraction (&end, 1, 2);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_union (&dest, &range, &range2) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&start, 1, 5);
  gst_value_set_fraction (&end, 2, 3);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_compare (&dest, &range2) == GST_VALUE_EQUAL);
  g_value_unset (&dest);
  /* Same, but swapped args */
  gst_value_set_fraction (&start, 1, 5);
  gst_value_set_fraction (&end, 1, 2);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_union (&dest, &range2, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_FRACTION_RANGE);
  gst_value_set_fraction (&start, 1, 5);
  gst_value_set_fraction (&end, 2, 3);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_compare (&dest, &range2) == GST_VALUE_EQUAL);
  g_value_unset (&dest);

  /* Check that non intersection ranges don't intersect */
  gst_value_set_fraction (&start, 4, 2);
  gst_value_set_fraction (&end, 5, 2);
  gst_value_set_fraction_range (&range2, &start, &end);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == FALSE);

  /* [1/4, 2/3] ∪ [4/2, 5/2] should fail */
  fail_unless (gst_value_union (&dest, &range, &range2) == FALSE);
  /* Same, but swapped args */
  fail_unless (gst_value_union (&dest, &range2, &range) == FALSE);

  g_value_unset (&start);
  g_value_unset (&end);
  g_value_unset (&range);
  g_value_unset (&range2);
  g_value_unset (&src);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_format_enum)
{
  GstStructure *s, *s2;
  GstFormat foobar_fmt;
  gchar *str, *str2, *end = NULL;

  /* make sure custom formats are serialised properly as well */
  foobar_fmt = gst_format_register ("foobar", "GST_FORMAT_FOOBAR");
  fail_unless (foobar_fmt != GST_FORMAT_UNDEFINED);

  s = gst_structure_new ("foo/bar", "format1", GST_TYPE_FORMAT,
      GST_FORMAT_BYTES, "format2", GST_TYPE_FORMAT, GST_FORMAT_TIME,
      "format3", GST_TYPE_FORMAT, GST_FORMAT_DEFAULT, "format4",
      GST_TYPE_FORMAT, foobar_fmt, NULL);

  str = gst_structure_to_string (s);
  GST_LOG ("Got structure string '%s'", GST_STR_NULL (str));
  fail_unless (str != NULL);
  fail_unless (strstr (str, "time") != NULL);
  fail_unless (strstr (str, "byte") != NULL);
  fail_unless (strstr (str, "default") != NULL);
  fail_unless (strstr (str, "FOOBAR") != NULL);

  s2 = gst_structure_from_string (str, &end);
  fail_unless (s2 != NULL);

  str2 = gst_structure_to_string (s2);
  fail_unless (str2 != NULL);

  fail_unless (g_str_equal (str, str2));

  g_free (str);
  g_free (str2);
  gst_structure_free (s);
  gst_structure_free (s2);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_value_array)
{
  GValue v = G_VALUE_INIT, v2 = G_VALUE_INIT, v3 = G_VALUE_INIT;
  gchar *str = NULL;

  g_value_init (&v, GST_TYPE_ARRAY);
  g_value_init (&v2, GST_TYPE_ARRAY);
  g_value_init (&v3, G_TYPE_DOUBLE);
  g_value_set_double (&v3, 1);
  gst_value_array_append_value (&v2, &v3);
  g_value_unset (&v3);
  g_value_init (&v3, G_TYPE_DOUBLE);
  g_value_set_double (&v3, 0);
  gst_value_array_append_value (&v2, &v3);
  g_value_unset (&v3);
  gst_value_array_append_value (&v, &v2);
  g_value_unset (&v2);

  str = gst_value_serialize (&v);

  g_value_init (&v2, GST_TYPE_ARRAY);
  fail_unless (gst_value_deserialize (&v2, str));
  fail_unless (gst_value_compare (&v, &v2) == 0);

  g_value_unset (&v2);
  g_value_unset (&v);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_compare_caps)
{
  GValue value = { 0 }
  , value2 = {
    0
  };

  g_value_init (&value, GST_TYPE_CAPS);
  g_value_init (&value2, GST_TYPE_CAPS);
  g_value_take_boxed (&value, NULL);
  g_value_take_boxed (&value2, NULL);

  fail_unless_equals_int (gst_value_compare (&value, &value2), GST_VALUE_EQUAL);

  g_value_take_boxed (&value, gst_caps_new_empty_simple ("something"));

  fail_unless_equals_int (gst_value_compare (&value, &value2),
      GST_VALUE_UNORDERED);

  g_value_unset (&value);
  g_value_unset (&value2);

}

GST_END_TEST;

static void
_test_serialize_deserialize_boxed_in_structure (const gpointer boxed_value,
    GType type)
{
  GValue value = G_VALUE_INIT, str_val = G_VALUE_INIT;
  const GValue *value_after;
  GstStructure *s, *s2;
  const gchar *first_str_val = "first \" string", *second_str_val =
      "second \" string";
  gchar *str, *str2, *end;

  g_value_init (&value, type);
  g_value_init (&str_val, G_TYPE_STRING);
  g_value_set_boxed (&value, boxed_value);

  s = gst_structure_new_empty ("test-struct");
  g_value_set_string (&str_val, first_str_val);
  gst_structure_set_value (s, "first", &str_val);
  gst_structure_set_value (s, "test-value", &value);
  g_value_set_string (&str_val, second_str_val);
  gst_structure_set_value (s, "second", &str_val);

  /* serialize the values in the structure */
  str = gst_structure_to_string (s);
  fail_unless (str != NULL);
  GST_DEBUG ("Got structure string '%s'", str);

  /* recreate the structure */
  s2 = gst_structure_from_string (str, &end);
  fail_unless (s2 != NULL);
  fail_unless (end[0] == '\0');

  /* make sure the new structure serializes to the same string */
  str2 = gst_structure_to_string (s2);
  fail_unless_equals_string (str, str2);

  /* test for equality if values can be compared */
  value_after = gst_structure_get_value (s2, "test-value");
  fail_unless (value_after != NULL);
  fail_unless (G_VALUE_TYPE (value_after) == G_VALUE_TYPE (&value));
  if (gst_value_can_compare (&value, value_after))
    fail_unless (gst_value_compare (&value, value_after) == GST_VALUE_EQUAL);

  /* test to make sure that the string values are still present, and
   * haven't been gobbled by the value serialization */
  fail_unless_equals_string (gst_structure_get_string (s2, "first"),
      first_str_val);
  fail_unless_equals_string (gst_structure_get_string (s2, "second"),
      second_str_val);

  /* cleanup */
  gst_structure_free (s);
  gst_structure_free (s2);
  g_free (str);
  g_free (str2);
  g_value_unset (&value);
  g_value_unset (&str_val);
}

GST_START_TEST (test_serialize_deserialize_caps)
{
  GValue value = G_VALUE_INIT, value2 = G_VALUE_INIT;
  GstCaps *incaps = gst_caps_new_simple ("caps/internal",
      "in-field", G_TYPE_INT, 20, "in-field2",
      G_TYPE_STRING, "some in ternal field", NULL);
  GstCaps *test_caps[] = {
    gst_caps_new_simple ("test/caps",
        "foo", G_TYPE_INT, 10, "bar", G_TYPE_STRING, "test",
        "int-caps", GST_TYPE_CAPS, incaps, NULL),
    gst_caps_new_any (),
    gst_caps_new_empty ()
  };
  GstCaps *caps, *caps2;
  gchar *serialized;
  gint i;

  gst_caps_unref (incaps);
  g_value_init (&value, GST_TYPE_CAPS);
  g_value_init (&value2, GST_TYPE_CAPS);

  for (i = 0; i < G_N_ELEMENTS (test_caps); i++) {
    caps = test_caps[i];
    fail_if (GST_CAPS_REFCOUNT_VALUE (caps) != 1);

    /* and assign caps to gvalue */
    g_value_take_boxed (&value, caps);
    fail_if (GST_CAPS_REFCOUNT_VALUE (caps) != 1);

    /* now serialize it */
    serialized = gst_value_serialize (&value);
    GST_DEBUG ("serialized caps to %s", serialized);
    fail_unless (serialized != NULL);

    /* refcount should not change */
    fail_if (GST_CAPS_REFCOUNT_VALUE (caps) != 1);

    /* now deserialize again */
    fail_unless (gst_value_deserialize (&value2, serialized));

    caps2 = g_value_get_boxed (&value2);
    fail_if (GST_CAPS_REFCOUNT_VALUE (caps2) != 1);

    /* they should be equal */
    fail_unless (gst_caps_is_equal (caps, caps2));
    fail_unless (gst_caps_is_any (caps) == gst_caps_is_any (caps2));

    _test_serialize_deserialize_boxed_in_structure (caps, GST_TYPE_CAPS);
    /* cleanup */
    g_free (serialized);
  }
  g_value_unset (&value);
  g_value_unset (&value2);
}

GST_END_TEST;

GST_START_TEST (test_int_range)
{
  GValue range = { 0, };
  GValue start = { 0, };
  GValue end = { 0, };
  GValue src = { 0, };
  GValue dest = { 0, };
  GValue range2 = { 0, };

  g_value_init (&range, GST_TYPE_INT_RANGE);
  g_value_init (&range2, GST_TYPE_INT_RANGE);
  g_value_init (&start, G_TYPE_INT);
  g_value_init (&end, G_TYPE_INT);
  g_value_init (&src, G_TYPE_INT);

  g_value_set_int (&src, 2);

  /* Check that a intersection of int & range = int */
  gst_value_set_int_range (&range, 1, 5);

  fail_unless (gst_value_intersect (&dest, &src, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == G_TYPE_INT);
  fail_unless (gst_value_compare (&dest, &src) == GST_VALUE_EQUAL);

  /* Check that a intersection selects the overlapping range */
  gst_value_set_int_range (&range2, 2, 3);
  g_value_unset (&dest);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT_RANGE);

  fail_unless (gst_value_compare (&dest, &range2) == GST_VALUE_EQUAL);

  /* Check that non intersection ranges don't intersect */
  gst_value_set_int_range (&range2, 6, 7);
  g_value_unset (&dest);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == FALSE);

  gst_value_set_int_range (&range, -7, -6);
  fail_unless_equals_int (gst_value_get_int_range_min (&range), -7);
  fail_unless_equals_int (gst_value_get_int_range_max (&range), -6);
  gst_value_set_int_range (&range, -7, 7);
  fail_unless_equals_int (gst_value_get_int_range_min (&range), -7);
  fail_unless_equals_int (gst_value_get_int_range_max (&range), 7);

  g_value_unset (&start);
  g_value_unset (&end);
  g_value_unset (&range);
  g_value_unset (&range2);
  g_value_unset (&src);
}

GST_END_TEST;

GST_START_TEST (test_int64_range)
{
  GValue range = { 0, };
  GValue start = { 0, };
  GValue end = { 0, };
  GValue src = { 0, };
  GValue dest = { 0, };
  GValue range2 = { 0, };

  g_value_init (&range, GST_TYPE_INT64_RANGE);
  g_value_init (&range2, GST_TYPE_INT64_RANGE);
  g_value_init (&start, G_TYPE_INT64);
  g_value_init (&end, G_TYPE_INT64);
  g_value_init (&src, G_TYPE_INT64);

  g_value_set_int64 (&src, 2);

  /* Check that a intersection of int64 & range = int64 */
  gst_value_set_int64_range (&range, 1, 5);

  fail_unless (gst_value_intersect (&dest, &src, &range) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == G_TYPE_INT64);
  fail_unless (gst_value_compare (&dest, &src) == GST_VALUE_EQUAL);

  /* Check that a intersection selects the overlapping range */
  gst_value_set_int64_range (&range2, 2, 3);
  g_value_unset (&dest);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == TRUE);
  fail_unless (G_VALUE_TYPE (&dest) == GST_TYPE_INT64_RANGE);

  fail_unless (gst_value_compare (&dest, &range2) == GST_VALUE_EQUAL);

  /* Check that non intersection ranges don't intersect */
  gst_value_set_int64_range (&range2, 6, 7);
  g_value_unset (&dest);
  fail_unless (gst_value_intersect (&dest, &range, &range2) == FALSE);

  g_value_unset (&start);
  g_value_unset (&end);
  g_value_unset (&range);
  g_value_unset (&range2);
  g_value_unset (&src);
}

GST_END_TEST;

GST_START_TEST (test_serialize_int64_range)
{
  int i = 0;

  gint64 int64_ranges[] = {
    0, 5,
    0, G_MAXINT,
    5, G_MAXINT32,
    5, G_MAXINT64,
  };
  gint int64_ranges_size = sizeof (int64_ranges) / sizeof (int64_ranges[0]) / 2;

  gchar *int64_range_strings[] = {
    g_strdup ("[ 0, 5 ]"),
    g_strdup_printf ("[ 0, %" G_GINT64_FORMAT " ]", (gint64) G_MAXINT),
    g_strdup_printf ("[ 5, %" G_GINT64_FORMAT " ]", (gint64) G_MAXINT32),
    g_strdup_printf ("[ 5, %" G_GINT64_FORMAT " ]", G_MAXINT64),
  };
  gint int64_range_strings_size =
      sizeof (int64_range_strings) / sizeof (int64_range_strings[0]);

  fail_unless (int64_ranges_size == int64_range_strings_size);

  while (i + 1 < (int64_ranges_size * 2)) {
    if ((i + 1) % 2) {
      gchar *str;
      gchar *str2;
      GValue value = { 0 };
      const GValue *deserialized_value;
      int idx = i / 2;
      GstStructure *s;

      g_value_init (&value, GST_TYPE_INT64_RANGE);

      /* check serialization */
      gst_value_set_int64_range (&value, int64_ranges[i], int64_ranges[i + 1]);
      str = gst_value_serialize (&value);
      fail_unless (strcmp (str, int64_range_strings[idx]) == 0);
      g_free (int64_range_strings[idx]);
      g_value_unset (&value);

      /* now deserialize again to an int64 range */
      s = gst_structure_new ("foo/bar", "range", GST_TYPE_INT64_RANGE,
          int64_ranges[i], int64_ranges[i + 1], NULL);
      deserialized_value = gst_structure_get_value (s, "range");
      fail_unless (GST_VALUE_HOLDS_INT64_RANGE (deserialized_value) == TRUE);
      str2 = gst_value_serialize (deserialized_value);

      fail_unless (gst_value_get_int64_range_min (deserialized_value) ==
          int64_ranges[i]);
      fail_unless (gst_value_get_int64_range_max (deserialized_value) ==
          int64_ranges[i + 1]);

      gst_structure_free (s);
      g_free (str);
      g_free (str2);
    }
    i++;
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_int_range)
{
  GstStructure *s;
  gchar *str, *str2;
  gchar *end = NULL;
  const GValue *deserialized_value;

  /* check a valid int_range deserialization */
  str = g_strdup_printf ("foo/bar, range=[ 1, %d ];", G_MAXINT);
  s = gst_structure_from_string (str, &end);
  fail_unless (*end == '\0');
  deserialized_value = gst_structure_get_value (s, "range");
  fail_unless (GST_VALUE_HOLDS_INT_RANGE (deserialized_value) == TRUE);
  fail_unless (gst_value_get_int_range_min (deserialized_value) == 1);
  fail_unless (gst_value_get_int_range_max (deserialized_value) == G_MAXINT);
  gst_structure_free (s);
  end = NULL;
  g_free (str);

  /* check invalid int_range deserialization */
  str =
      g_strdup_printf ("foo/bar, range=[ 1, %" G_GINT64_FORMAT " ];",
      (gint64) G_MAXINT + 1);
  s = gst_structure_from_string (str, &end);
  fail_unless (s == NULL);
  g_free (str);
  str =
      g_strdup_printf ("foo/bar, range=[ %" G_GINT64_FORMAT ", %"
      G_GINT64_FORMAT " ];", (gint64) G_MAXINT, (gint64) G_MAXINT + 1);
  s = gst_structure_from_string (str, NULL);
  fail_unless (s == NULL);
  end = NULL;
  g_free (str);

  /* check a valid int64_range deserialization. Those ranges need to
   * be explicit about their storage type. */
  str = g_strdup_printf ("foo/bar, range=(gint64)[ 1, %d ];", G_MAXINT);
  s = gst_structure_from_string (str, &end);
  fail_unless (*end == '\0');
  deserialized_value = gst_structure_get_value (s, "range");
  fail_unless (GST_VALUE_HOLDS_INT64_RANGE (deserialized_value) == TRUE);
  fail_unless (gst_value_get_int64_range_min (deserialized_value) == 1);
  fail_unless (gst_value_get_int64_range_max (deserialized_value) == G_MAXINT);
  str2 = gst_structure_to_string (s);
  fail_unless (strcmp (str, str2) == 0);
  gst_structure_free (s);
  end = NULL;
  g_free (str);
  g_free (str2);

  /* check invalid int64_range (starting with a gint) deserialization */
  str =
      g_strdup_printf ("foo/bar, range=(gint64)[ 1, %" G_GUINT64_FORMAT " ];",
      (guint64) G_MAXINT64 + 1);
  s = gst_structure_from_string (str, &end);
  fail_unless (s == NULL);
  end = NULL;
  g_free (str);

  /* check invalid int64_range deserialization into a int64_range */
  str =
      g_strdup_printf ("foo/bar, range=(gint64)[ %" G_GINT64_FORMAT ", %"
      G_GUINT64_FORMAT " ];", (gint64) G_MAXINT, (guint64) G_MAXINT64 + 1);
  s = gst_structure_from_string (str, NULL);
  fail_unless (s == NULL);
  g_free (str);

  /* check invalid int64_range deserialization into a int_range */
  str =
      g_strdup_printf ("foo/bar, range=[ %" G_GINT64_FORMAT ", %"
      G_GUINT64_FORMAT " ];", (gint64) G_MAXINT, (guint64) G_MAXINT64 + 1);
  s = gst_structure_from_string (str, &end);
  fail_unless (s == NULL);
  fail_unless (end == NULL);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_stepped_range_collection)
{
  GstStructure *s;
  const GValue *v;

  s = gst_structure_new ("foo/bar", "range", GST_TYPE_INT_RANGE, 8, 12, NULL);
  fail_unless (s != NULL);
  v = gst_structure_get_value (s, "range");
  fail_unless (v != NULL);
  fail_unless (gst_value_get_int_range_min (v) == 8);
  fail_unless (gst_value_get_int_range_max (v) == 12);
  fail_unless (gst_value_get_int_range_step (v) == 1);
  gst_structure_free (s);

  s = gst_structure_new ("foo/bar", "range", GST_TYPE_INT64_RANGE, (gint64) 8,
      (gint64) 12, NULL);
  fail_unless (s != NULL);
  v = gst_structure_get_value (s, "range");
  fail_unless (v != NULL);
  fail_unless (gst_value_get_int64_range_min (v) == 8);
  fail_unless (gst_value_get_int64_range_max (v) == 12);
  fail_unless (gst_value_get_int64_range_step (v) == 1);
  gst_structure_free (s);
}

GST_END_TEST;

GST_START_TEST (test_stepped_int_range_parsing)
{
  gchar *str;
  guint n;
  gchar *end = NULL;
  GstStructure *s;

  static const gchar *good_ranges[] = {
    "[0, 1, 1]",
    "[-2, 2, 2]",
    "[16, 4096, 16]",
  };

  static const gchar *bad_ranges[] = {
    "[0, 1, -1]",
    "[1, 2, 2]",
    "[2, 3, 2]",
    "[0, 0, 0]",
    "[0, 0, 1]",
    "[1, 2, 0]",
    "[1, 1, 1]",
  };

  /* check we can parse good ranges */
  for (n = 0; n < G_N_ELEMENTS (good_ranges); ++n) {
    str = g_strdup_printf ("foo/bar, range=%s", good_ranges[n]);
    s = gst_structure_from_string (str, &end);
    fail_unless (s != NULL);
    fail_unless (*end == '\0');
    gst_structure_free (s);
    s = NULL;
    g_free (str);
  }

  /* check we cannot parse bad ranges */
  for (n = 0; n < G_N_ELEMENTS (bad_ranges); ++n) {
    str = g_strdup_printf ("foo/bar, range=%s", bad_ranges[n]);
    s = gst_structure_from_string (str, &end);
    fail_unless (s == NULL);
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_stepped_int_range_ops)
{
  gchar *str1, *str2, *str3;
  guint n;
  GstStructure *s1, *s2, *s3;
  const GValue *v1, *v2, *v3;

  static const struct
  {
    const gchar *set1;
    const gchar *op;
    const gchar *set2;
    const gchar *result;
  } ranges[] = {
    {
        "[16, 4096, 16]", "inter", "[100, 200, 10]", "160"}, {
        "[16, 4096, 16]", "inter", "[100, 200, 100]", NULL}, {
        "[16, 4096, 16]", "inter", "[0, 512, 256]", "[256, 512, 256]"}, {
        "[16, 32, 16]", "union", "[32, 96, 16]", "[16, 96, 16]"}, {
        "[16, 32, 16]", "union", "[48, 96, 16]", "[16, 96, 16]"}, {
        "[112, 192, 16]", "union", "[48, 96, 16]", "[48, 192, 16]"}, {
        "[16, 32, 16]", "union", "[64, 96, 16]", NULL}, {
        "[112, 192, 16]", "union", "[48, 96, 8]", NULL}, {
        "[10, 20, 5]", "union", "10", "[10, 20, 5]"}, {
        "[10, 20, 5]", "union", "20", "[10, 20, 5]"}, {
        "[10, 20, 5]", "union", "15", "[10, 20, 5]"}, {
        "[10, 20, 5]", "union", "5", "[5, 20, 5]"}, {
        "[10, 20, 5]", "union", "12", NULL}, {
        "[10, 20, 5]", "union", "30", NULL}, {
        "[10, 20, 5]", "union", "25", "[10, 25, 5]"},
  };

  for (n = 0; n < G_N_ELEMENTS (ranges); ++n) {
    gchar *end = NULL;
    GValue dest = { 0 };
    gboolean ret;

    str1 = g_strdup_printf ("foo/bar, range=%s", ranges[n].set1);
    s1 = gst_structure_from_string (str1, &end);
    fail_unless (s1 != NULL);
    fail_unless (*end == '\0');
    v1 = gst_structure_get_value (s1, "range");
    fail_unless (v1 != NULL);

    str2 = g_strdup_printf ("foo/bar, range=%s", ranges[n].set2);
    s2 = gst_structure_from_string (str2, &end);
    fail_unless (s2 != NULL);
    fail_unless (*end == '\0');
    v2 = gst_structure_get_value (s2, "range");
    fail_unless (v2 != NULL);

    if (!strcmp (ranges[n].op, "inter")) {
      ret = gst_value_intersect (&dest, v1, v2);
    } else if (!strcmp (ranges[n].op, "union")) {
      ret = gst_value_union (&dest, v1, v2);
    } else {
      fail_unless (FALSE);
      ret = FALSE;
    }

    if (ranges[n].result) {
      fail_unless (ret);
    } else {
      fail_unless (!ret);
    }

    if (ret) {
      str3 = g_strdup_printf ("foo/bar, range=%s", ranges[n].result);
      s3 = gst_structure_from_string (str3, &end);
      fail_unless (s3 != NULL);
      fail_unless (*end == '\0');
      v3 = gst_structure_get_value (s3, "range");
      fail_unless (v3 != NULL);

      if (gst_value_compare (&dest, v3) != GST_VALUE_EQUAL) {
        GST_ERROR ("%s %s %s yielded %s, expected %s", str1, ranges[n].op, str2,
            gst_value_serialize (&dest), gst_value_serialize (v3));
        fail_unless (FALSE);
      }

      gst_structure_free (s3);
      g_free (str3);

      g_value_unset (&dest);
    }

    gst_structure_free (s2);
    g_free (str2);
    gst_structure_free (s1);
    g_free (str1);
  }
}

GST_END_TEST;

GST_START_TEST (test_structure_basic)
{
  GstStructure *s1, *s2;
  GValue v1 = G_VALUE_INIT, v2 = G_VALUE_INIT;

  /* sanity test */
  s1 = gst_structure_from_string ("foo,bar=1", NULL);
  g_value_init (&v1, GST_TYPE_STRUCTURE);
  gst_value_set_structure (&v1, s1);
  fail_unless (gst_structure_is_equal (s1, gst_value_get_structure (&v1)));

  s2 = gst_structure_copy (s1);
  g_value_init (&v2, GST_TYPE_STRUCTURE);
  gst_value_set_structure (&v2, s2);

  /* can do everything but subtract */
  fail_unless (gst_value_can_compare (&v1, &v2));
  fail_unless (gst_value_can_intersect (&v1, &v2));
  fail_unless (!gst_value_can_subtract (&v1, &v2));
  fail_unless (gst_value_can_union (&v1, &v2));

  gst_structure_free (s1);
  gst_structure_free (s2);
  g_value_unset (&v1);
  g_value_unset (&v2);
}

GST_END_TEST;

GST_START_TEST (test_structure_single_ops)
{
  static const struct
  {
    const gchar *str1;
    gboolean is_fixed;
    gboolean can_fixate;
  } single_struct[] = {
    {
        "foo,bar=(int)1", TRUE, TRUE}, {
        "foo,bar=(int)[1,2]", FALSE, TRUE},
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (single_struct); i++) {
    GstStructure *s1 = gst_structure_from_string (single_struct[i].str1, NULL);
    GValue v1 = G_VALUE_INIT;
    GValue v2 = G_VALUE_INIT;

    fail_unless (s1 != NULL);

    GST_DEBUG ("checking structure %" GST_PTR_FORMAT, s1);

    g_value_init (&v1, GST_TYPE_STRUCTURE);
    gst_value_set_structure (&v1, s1);

    fail_unless (gst_value_is_fixed (&v1) == single_struct[i].is_fixed);
    fail_unless (gst_value_fixate (&v2, &v1) == single_struct[i].can_fixate);
    if (single_struct[i].can_fixate)
      g_value_unset (&v2);

    g_value_unset (&v1);
    gst_structure_free (s1);
  }
}

GST_END_TEST;

GST_START_TEST (test_structure_ops)
{
  struct
  {
    const gchar *str1;
    const gchar *str2;
    const gchar *op;
    gint ret;
    GType str_type;
  } comparisons[] = {
    /* *INDENT-OFF* */
    {"foo,bar=(int)1", "foo,bar=(int)1", "compare", GST_VALUE_EQUAL, 0},
    {"foo,bar=(int)1", "foo,bar=(int)1", "is_subset", TRUE, 0},
    {"foo,bar=(int)1", "foo,bar=(int)1", "intersect", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)1", "foo,bar=(int)1", "union", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)[1,2]", "foo,bar=(int)1", "compare", GST_VALUE_UNORDERED, 0},
    {"foo,bar=(int)[1,2]", "foo,bar=(int)1", "is_subset", FALSE, 0},
    {"foo,bar=(int)[1,2]", "foo,bar=(int)1", "intersect", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)[1,2]", "foo,bar=(int)1", "union", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)1", "foo,bar=(int)[1,2]", "compare", GST_VALUE_UNORDERED, 0},
    {"foo,bar=(int)1", "foo,bar=(int)[1,2]", "is_subset", TRUE, 0},
    {"foo,bar=(int)1", "foo,bar=(int)[1,2]", "intersect", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)1", "foo,bar=(int)[1,2]", "union", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)1", "foo,bar=(int)2", "compare", GST_VALUE_UNORDERED, 0},
    {"foo,bar=(int)1", "foo,bar=(int)2", "is_subset", FALSE, 0},
    {"foo,bar=(int)1", "foo,bar=(int)2", "intersect", FALSE, 0},
    {"foo,bar=(int)1", "foo,bar=(int)2", "union", TRUE, GST_TYPE_STRUCTURE},
    {"foo,bar=(int)1", "baz,bar=(int)1", "compare", GST_VALUE_UNORDERED, 0},
    {"foo,bar=(int)1", "baz,bar=(int)1", "is_subset", FALSE, 0},
    {"foo,bar=(int)1", "baz,bar=(int)1", "intersect", FALSE, 0},
#if 0
    /* deserializing lists is not implemented (but this should still work!) */
    {"foo,bar=(int)1", "baz,bar=(int)1", "union", TRUE, G_TYPE_LIST},
#endif
    /* *INDENT-ON* */
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (comparisons); i++) {
    GstStructure *s1 = gst_structure_from_string (comparisons[i].str1, NULL);
    GstStructure *s2 = gst_structure_from_string (comparisons[i].str2, NULL);
    GValue v1 = G_VALUE_INIT, v2 = G_VALUE_INIT, v3 = G_VALUE_INIT;

    fail_unless (s1 != NULL);
    fail_unless (s2 != NULL);

    GST_DEBUG ("checking %s with structure1 %" GST_PTR_FORMAT " structure2 %"
        GST_PTR_FORMAT " is %d", comparisons[i].op, s1, s2, comparisons[i].ret);

    g_value_init (&v1, GST_TYPE_STRUCTURE);
    gst_value_set_structure (&v1, s1);
    g_value_init (&v2, GST_TYPE_STRUCTURE);
    gst_value_set_structure (&v2, s2);

    if (g_strcmp0 (comparisons[i].op, "compare") == 0) {
      fail_unless (gst_value_compare (&v1, &v2) == comparisons[i].ret);
    } else if (g_strcmp0 (comparisons[i].op, "is_subset") == 0) {
      fail_unless (gst_value_is_subset (&v1, &v2) == comparisons[i].ret);
    } else {
      if (g_strcmp0 (comparisons[i].op, "intersect") == 0) {
        fail_unless (gst_value_intersect (&v3, &v1, &v2) == comparisons[i].ret);
      } else if (g_strcmp0 (comparisons[i].op, "union") == 0) {
        fail_unless (gst_value_union (&v3, &v1, &v2) == comparisons[i].ret);
      }
      if (comparisons[i].ret) {
        GValue result = G_VALUE_INIT;
        gchar *str;

        str = gst_value_serialize (&v3);
        GST_LOG ("result %s", str);

        g_value_init (&result, comparisons[i].str_type);
        fail_unless (gst_value_deserialize (&result, str));
        g_free (str);
        fail_unless (gst_value_compare (&result, &v3) == GST_VALUE_EQUAL);
        g_value_unset (&v3);
        g_value_unset (&result);
      }
    }

    gst_structure_free (s1);
    gst_structure_free (s2);
    g_value_unset (&v1);
    g_value_unset (&v2);
  }
}

GST_END_TEST;

static gpointer
get_serialize_deserialize_boxed (const gpointer boxed, GType type)
{
  gchar *serialized, *cmp;
  GValue value = G_VALUE_INIT, value2 = G_VALUE_INIT;
  gpointer ret;

  g_value_init (&value, type);
  g_value_init (&value2, type);

  g_value_set_boxed (&value, boxed);
  serialized = gst_value_serialize (&value);
  fail_unless (serialized != NULL);
  GST_DEBUG ("serialized to %s", serialized);
  fail_unless (gst_value_deserialize (&value2, serialized));
  cmp = gst_value_serialize (&value2);
  fail_unless_equals_string (cmp, serialized);

  ret = g_value_dup_boxed (&value2);

  g_free (serialized);
  g_free (cmp);
  g_value_unset (&value);
  g_value_unset (&value2);
  return ret;
}

GST_START_TEST (test_serialize_deserialize_structure)
{
  GstStructure *instr = gst_structure_new ("structure/internal",
      "in-field", G_TYPE_INT, 20, "in-field2",
      G_TYPE_STRING, "some in ternal field", NULL);
  GstStructure *test_str[] = {
    gst_structure_new ("test/structure",
        "foo", G_TYPE_INT, 10, "bar", G_TYPE_STRING, "test",
        "int-str", GST_TYPE_STRUCTURE, instr, NULL),
    gst_structure_new_empty ("empty")
  };
  gint i;
  GstStructure *str, *str2;

  gst_structure_free (instr);
  for (i = 0; i < G_N_ELEMENTS (test_str); i++) {
    str = test_str[i];
    str2 = get_serialize_deserialize_boxed (str, GST_TYPE_STRUCTURE);
    fail_unless (gst_structure_is_equal (str, str2));

    _test_serialize_deserialize_boxed_in_structure (str, GST_TYPE_STRUCTURE);

    gst_structure_free (str);
    gst_structure_free (str2);
  }
}

GST_END_TEST;

static void
setup_test_value_array (GValue * value)
{
  GValueArray *array;
  GValue v = G_VALUE_INIT;

  g_value_init (&v, G_TYPE_INT);
  g_value_init (value, G_TYPE_VALUE_ARRAY);

  array = g_value_array_new (3);
  g_value_set_int (&v, 1);
  g_value_array_append (array, &v);
  g_value_set_int (&v, 2);
  g_value_array_append (array, &v);
  g_value_set_int (&v, 3);
  g_value_array_append (array, &v);

  g_value_take_boxed (value, array);
}

static void
test_revert_array_transform (GValue * v1, GValue * v2)
{
  GValueArray *array;

  g_value_reset (v1);

  fail_unless (g_value_transform (v2, v1));
  array = g_value_get_boxed (v1);
  fail_unless (array->n_values == 3);
  fail_unless (g_value_get_int (g_value_array_get_nth (array, 0)) == 1);
  fail_unless (g_value_get_int (g_value_array_get_nth (array, 1)) == 2);
  fail_unless (g_value_get_int (g_value_array_get_nth (array, 2)) == 3);
}

GST_START_TEST (test_transform_array)
{
  GValue v1 = G_VALUE_INIT, v2 = G_VALUE_INIT;

  setup_test_value_array (&v1);

  g_value_init (&v2, GST_TYPE_ARRAY);

  fail_unless (g_value_transform (&v1, &v2));
  fail_unless (gst_value_array_get_size (&v2) == 3);
  fail_unless (g_value_get_int (gst_value_array_get_value (&v2, 0)) == 1);
  fail_unless (g_value_get_int (gst_value_array_get_value (&v2, 1)) == 2);
  fail_unless (g_value_get_int (gst_value_array_get_value (&v2, 2)) == 3);

  test_revert_array_transform (&v1, &v2);

  g_value_unset (&v1);
  g_value_unset (&v2);
}

GST_END_TEST;

GST_START_TEST (test_transform_list)
{
  GValue v1 = G_VALUE_INIT, v2 = G_VALUE_INIT;

  setup_test_value_array (&v1);

  g_value_init (&v2, GST_TYPE_LIST);

  fail_unless (g_value_transform (&v1, &v2));
  fail_unless (gst_value_list_get_size (&v2) == 3);
  fail_unless (g_value_get_int (gst_value_list_get_value (&v2, 0)) == 1);
  fail_unless (g_value_get_int (gst_value_list_get_value (&v2, 1)) == 2);
  fail_unless (g_value_get_int (gst_value_list_get_value (&v2, 2)) == 3);

  test_revert_array_transform (&v1, &v2);

  g_value_unset (&v1);
  g_value_unset (&v2);
}

GST_END_TEST;

GST_START_TEST (test_serialize_null_array)
{
  gchar *serialized;
  GValue v = G_VALUE_INIT;

  g_value_init (&v, G_TYPE_VALUE_ARRAY);

  g_value_set_boxed (&v, NULL);
  serialized = gst_value_serialize (&v);
  fail_unless_equals_string (serialized, "<  >");
  g_value_unset (&v);
  g_free (serialized);
}

GST_END_TEST;

GST_START_TEST (test_transform_array_to_string)
{
  GValue v = G_VALUE_INIT, s = G_VALUE_INIT;
  GValue iv = G_VALUE_INIT;

  g_value_init (&v, GST_TYPE_ARRAY);
  g_value_init (&iv, G_TYPE_INT);
  g_value_set_int (&iv, 1);
  gst_value_array_append_value (&v, &iv);
  g_value_set_int (&iv, 2);
  gst_value_array_append_value (&v, &iv);
  g_value_set_int (&iv, 3);
  gst_value_array_append_value (&v, &iv);
  g_value_unset (&iv);

  g_value_init (&s, G_TYPE_STRING);
  fail_unless (g_value_transform (&v, &s));
  fail_unless_equals_string (g_value_get_string (&s), "< 1, 2, 3 >");

  g_value_unset (&v);
  g_value_unset (&s);
}

GST_END_TEST;

GST_START_TEST (test_transform_null_array_to_string)
{
  GValue v = G_VALUE_INIT, s = G_VALUE_INIT;

  g_value_init (&v, G_TYPE_VALUE_ARRAY);
  g_value_set_boxed (&v, NULL);

  g_value_init (&s, G_TYPE_STRING);

  fail_unless (g_value_transform (&v, &s));
  fail_unless_equals_string (g_value_get_string (&s), "<  >");

  g_value_unset (&v);
  g_value_unset (&s);
}

GST_END_TEST;

GST_START_TEST (test_transform_list_to_string)
{
  GValue v = G_VALUE_INIT, s = G_VALUE_INIT;
  GValue iv = G_VALUE_INIT;

  g_value_init (&v, GST_TYPE_LIST);
  g_value_init (&iv, G_TYPE_INT);
  g_value_set_int (&iv, 1);
  gst_value_list_append_value (&v, &iv);
  g_value_set_int (&iv, 2);
  gst_value_list_append_value (&v, &iv);
  g_value_set_int (&iv, 3);
  gst_value_list_append_value (&v, &iv);
  g_value_unset (&iv);

  g_value_init (&s, G_TYPE_STRING);
  fail_unless (g_value_transform (&v, &s));
  fail_unless_equals_string (g_value_get_string (&s), "{ 1, 2, 3 }");

  g_value_unset (&v);
  g_value_unset (&s);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_array)
{
  GValue value = { 0 };
  const gchar *strings[] = {
    "{ test, }",
    "{ , }",
    "{ test,, }",
    "{ , , }",
  };
  gint results_size[] = { 1, 0, -1, -1 };       /* -1 means deserialization should fail */
  int i;

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    /* Workaround a bug in our parser that would lead to segfaults
     * when deserializing container types using static strings */
    gchar *str = g_strdup (strings[i]);
    g_value_init (&value, GST_TYPE_LIST);

    if (results_size[i] == -1) {
      fail_if (gst_value_deserialize (&value, str),
          "Should not be able to deserialize %s (%d) as list", str, i);
    } else {
      fail_unless (gst_value_deserialize (&value, str),
          "could not deserialize %s (%d)", str, i);
      fail_unless (gst_value_list_get_size (&value) == results_size[i],
          "Wrong array size: %d. expected %d",
          gst_value_array_get_size (&value), results_size[i]);
    }

    g_value_unset (&value);
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_set)
{
  GValue value = { 0 };
  gchar *str;

  str = g_strdup ("{ test }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);

  str = g_strdup ("(/uniquelist){ test }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);

  str = g_strdup ("(/uniquelist){ test }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);

  str = g_strdup ("(string/uniquelist){ test }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);

  str = g_strdup ("(caps/uniquelist){ [s-name, sf-1=1] }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);

  str = g_strdup ("(caps/uniquelist){ [s-name, sf-1=1;s-name, sf-1=2] }");
  g_value_init (&value, GST_TYPE_UNIQUE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  g_value_unset (&value);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_deserialize_mixed_type_list_failures)
{
  GValue value = { 0 };
  const gchar *lists[] = {
    "{ I420, 1 }",              /* string then int */
    "{ 1, I420 }",              /* int then string */
    "{ 1, 2, foo }",            /* ints then string */
    "{ true, 1 }",              /* boolean then int */
    "{ 1, 1.5 }",               /* int then double */
  };
  const gchar *arrays[] = {
    "< I420, 1 >",
    "< 1, I420 >",
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (lists); ++i) {
    gchar *str = g_strdup (lists[i]);
    g_value_init (&value, GST_TYPE_LIST);
    fail_if (gst_value_deserialize (&value, str),
        "deserialized mixed-type list %s (%d), while it should have failed",
        str, i);
    g_value_unset (&value);
    g_free (str);
  }

  for (i = 0; i < G_N_ELEMENTS (arrays); ++i) {
    gchar *str = g_strdup (arrays[i]);
    g_value_init (&value, GST_TYPE_ARRAY);
    fail_if (gst_value_deserialize (&value, str),
        "deserialized mixed-type array %s (%d), while it should have failed",
        str, i);
    g_value_unset (&value);
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_caps_mixed_type_list)
{
  GstCaps *caps;

  caps = gst_caps_from_string ("video/x-raw, format = { I420, 1 }");
  fail_unless (caps == NULL, "mixed-type list field must not parse");

  caps = gst_caps_from_string ("video/x-raw, format = < I420, 1 >");
  fail_unless (caps == NULL, "mixed-type array field must not parse");
}

GST_END_TEST;

GST_START_TEST (test_deserialize_homogeneous_list_ok)
{
  GValue value = { 0 };
  const gchar *strings[] = {
    "{ I420, NV12, YV12 }",     /* strings */
    "{ 1, 2, 3 }",              /* ints */
    "{ 30/1, 60/1 }",           /* fractions */
    "{ 1.0, 2.5 }",             /* doubles */
    "{ I420 }",                 /* single element */
    "(string){ I420, 1 }",      /* cast pins the type, "1" becomes a string */
  };
  gint expected[] = { 3, 3, 2, 2, 1, 2 };
  const gchar *arrays[] = {
    "< 0, [ 5, 10 ] >",         /* int scalar next to an int range */
    "< [ 5, 10 ], 0 >",         /* order swapped */
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    gchar *str = g_strdup (strings[i]);
    g_value_init (&value, GST_TYPE_LIST);
    fail_unless (gst_value_deserialize (&value, str),
        "could not deserialize homogeneous list %s (%d)", str, i);
    fail_unless (gst_value_list_get_size (&value) == expected[i],
        "wrong list size for %s: %d, expected %d", str,
        gst_value_list_get_size (&value), expected[i]);
    g_value_unset (&value);
    g_free (str);
  }

  /* A scalar and a range of the same base type are compatible. */
  for (i = 0; i < G_N_ELEMENTS (arrays); ++i) {
    gchar *str = g_strdup (arrays[i]);
    g_value_init (&value, GST_TYPE_ARRAY);
    fail_unless (gst_value_deserialize (&value, str),
        "could not deserialize scalar+range array %s (%d)", str, i);
    fail_unless (gst_value_array_get_size (&value) == 2,
        "wrong array size for %s", str);
    g_value_unset (&value);
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_compare_list_with_fraction_range)
{
  GValue a = { 0 };
  GValue b = { 0 };
  gchar *sa = g_strdup ("(fraction){ [30/1, 60/1], 30/1 }");
  gchar *sb = g_strdup ("(fraction){ [30/1, 60/1], 45/1 }");

  g_value_init (&a, GST_TYPE_LIST);
  g_value_init (&b, GST_TYPE_LIST);
  fail_unless (gst_value_deserialize (&a, sa));
  fail_unless (gst_value_deserialize (&b, sb));

  /* A list may mix a fraction range with a scalar, so the compare must
   * type-check each pair. Otherwise the range's compare function would
   * dereference the scalar's numerator as a pointer. */
  fail_unless (gst_value_compare (&a, &b) == GST_VALUE_UNORDERED);
  fail_unless (gst_value_compare (&a, &a) == GST_VALUE_EQUAL);

  g_value_unset (&a);
  g_value_unset (&b);
  g_free (sa);
  g_free (sb);

  /* Same list built through the API, i.e. reachable without any parsing. */
  {
    GValue c = { 0 };
    GValue d = { 0 };
    GValue range = { 0 };
    GValue scalar = { 0 };

    g_value_init (&range, GST_TYPE_FRACTION_RANGE);
    gst_value_set_fraction_range_full (&range, 30, 1, 60, 1);
    g_value_init (&scalar, GST_TYPE_FRACTION);

    g_value_init (&c, GST_TYPE_LIST);
    gst_value_set_fraction (&scalar, 30, 1);
    gst_value_list_append_value (&c, &range);
    gst_value_list_append_value (&c, &scalar);

    g_value_init (&d, GST_TYPE_LIST);
    gst_value_set_fraction (&scalar, 45, 1);
    gst_value_list_append_value (&d, &range);
    gst_value_list_append_value (&d, &scalar);

    fail_unless (gst_value_compare (&c, &d) == GST_VALUE_UNORDERED);
    fail_unless (gst_value_compare (&c, &c) == GST_VALUE_EQUAL);

    g_value_unset (&range);
    g_value_unset (&scalar);
    g_value_unset (&c);
    g_value_unset (&d);
  }
}

GST_END_TEST;

/* A (caps) or (structure) cast inside a list hands the rest of the element to
 * the caps/structure parser, which must reject an invalid structure name as a
 * deserialize error instead of tripping a precondition. */
GST_START_TEST (test_deserialize_invalid_structure_name)
{
  static const gchar *const invalid[] = {
    "{(caps)/*e}",              /* oss-fuzz 4579240960655360 */
    "{(structure) 62++LT2++LT&\x9a" "E}",       /* oss-fuzz 5250994917933056 */
    "{(caps)0/T}",              /* name starts with a digit */
    "{(structure)\"\"}",        /* quoted empty name */
  };
  gint i;

  for (i = 0; i < G_N_ELEMENTS (invalid); i++) {
    GValue value = G_VALUE_INIT;
    gchar *str = g_strdup (invalid[i]);

    g_value_init (&value, GST_TYPE_LIST);
    fail_if (gst_value_deserialize (&value, str),
        "deserialized %s, while it should have failed", invalid[i]);
    g_value_unset (&value);
    g_free (str);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_caps_in_set_in_caps)
{
  GstCaps *caps = gst_caps_from_string ("video/x-raw,"
      " width = (int)10,"
      " tensors = (caps/uniquelist) {"
      "   ["
      "     tensor/strided,"
      "       tensor-id=tensor-a,"
      "       dims=<3>"
      "   ], ["
      "     tensor/strided,"
      "       tensor-id=tensor-b," "       dims=<3,5>" "   ]" "}");

  fail_unless (caps != NULL);
  gst_caps_unref (caps);

  caps = gst_caps_from_string ("video/x-raw,"
      " width = (int)10,"
      " tensors = (caps/uniquelist) {"
      "   ["
      "     tensor/strided,"
      "       tensor-id=tensor-a,"
      "       dims=<[3, 5]>"
      "   ], ["
      "     tensor/strided,"
      "       tensor-id=tensor-b," "       dims=<3, 5>" "   ]" "}");

  fail_unless (caps != NULL);
  gst_caps_unref (caps);

  caps = gst_caps_from_string ("video/x-raw,"
      " width = (int)10,"
      " tensors = (caps/uniquelist) {"
      "   ["
      "     tensor/strided,"
      "       tensor-id=tensor-a,"
      "       dims=<3>;"
      "     tensor/strided,"
      "       tensor-id=tensor-a," "       dims=<3, 5>" "   ]" "}");

  fail_unless (caps != NULL);
  gst_caps_unref (caps);

}

GST_END_TEST;

#define TEST_FLAGS_TYPE (test_flags_get_type())
static GType
test_flags_get_type (void)
{
  static const GFlagsValue values[] = {
    {1, "One", "one"},
    {1 << 1, "Two", "two"},
    {1 << 3, "Eight", "eight"},
    {0, NULL, NULL}
  };
  static GType id = 0;

  if (g_once_init_enter ((gsize *) & id)) {
    GType _id;

    _id = g_flags_register_static ("TestFlags", values);

    g_once_init_leave ((gsize *) & id, _id);
  }

  return id;
}

#define _RESULT(i) result_##i
#define RESULT(i) _RESULT(i)

GST_START_TEST (test_deserialize_with_pspec)
{
  GValue value = { 0 };
  GParamSpec *pspec;
  const gchar *strings[] = {
    "< one, 0>",
    "< one+eight, two >",
    "< 9, 0>",
  };
  int i;

  gint results[3][2] = {
    {1, 0},
    {9, 2},
    {9, 0}
  };

  pspec = gst_param_spec_array ("flags-array",
      "Flags Array", "An array of flags",
      g_param_spec_flags ("flags", "Flags", "Flags", TEST_FLAGS_TYPE, 0,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS),
      G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS);

  for (i = 0; i < G_N_ELEMENTS (strings); ++i) {
    int j;
    gchar *str = g_strdup (strings[i]);
    g_value_init (&value, GST_TYPE_ARRAY);

    fail_unless (gst_value_deserialize_with_pspec (&value, str, pspec),
        "could not deserialize %s (%d)", str, i);

    fail_unless (gst_value_array_get_size (&value) ==
        G_N_ELEMENTS (results[i]));

    for (j = 0; j < G_N_ELEMENTS (results[i]); j++) {
      const GValue *elem_value = gst_value_array_get_value (&value, j);
      fail_unless (G_VALUE_TYPE (elem_value) == TEST_FLAGS_TYPE);
      fail_unless_equals_int (g_value_get_flags (elem_value), results[i][j]);
    }

    g_value_unset (&value);
    g_free (str);
  }

  g_param_spec_unref (pspec);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_segment)
{
  GstSegment *seg, *seg2;

  seg = gst_segment_new ();
  gst_segment_init (seg, GST_FORMAT_DEFAULT);
  fail_unless (gst_segment_do_seek (seg, 1.2, GST_FORMAT_DEFAULT,
          GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET, 20, GST_SEEK_TYPE_SET, 30,
          NULL));
  seg2 = get_serialize_deserialize_boxed (seg, GST_TYPE_SEGMENT);
  fail_unless (gst_segment_is_equal (seg, seg2));

  _test_serialize_deserialize_boxed_in_structure (seg, GST_TYPE_SEGMENT);

  gst_segment_free (seg);
  gst_segment_free (seg2);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_caps_features)
{
  GstCapsFeatures *test_feats[] = {
    gst_caps_features_new_static_str ("abc:val1", "xyz:val2", NULL),
    gst_caps_features_new ("feat:val", NULL),
    gst_caps_features_new_any (),
    gst_caps_features_new_empty ()
  };
  gint i;
  GstCapsFeatures *feats, *feats2;

  for (i = 0; i < G_N_ELEMENTS (test_feats); i++) {
    feats = test_feats[i];
    fail_unless (feats != NULL);
    feats2 = get_serialize_deserialize_boxed (feats, GST_TYPE_CAPS_FEATURES);
    fail_unless (gst_caps_features_is_equal (feats, feats2));
    fail_unless (gst_caps_features_is_any (feats) ==
        gst_caps_features_is_any (feats2));

    _test_serialize_deserialize_boxed_in_structure (feats,
        GST_TYPE_CAPS_FEATURES);

    gst_caps_features_free (feats);
    gst_caps_features_free (feats2);
  }
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_tag_list)
{
  GstTagList *test_tags[] = {
    gst_tag_list_new (GST_TAG_TITLE, "A Title", GST_TAG_ARTIST, "Art櫱",
        GST_TAG_TRACK_NUMBER, 1, NULL),
    gst_tag_list_new_empty ()
  };
  gint i;
  GstTagList *tags, *tags2;

  for (i = 0; i < G_N_ELEMENTS (test_tags); i++) {
    tags = test_tags[i];
    fail_unless (tags != NULL);
    tags2 = get_serialize_deserialize_boxed (tags, GST_TYPE_TAG_LIST);
    fail_unless (gst_tag_list_is_equal (tags, tags2));

    _test_serialize_deserialize_boxed_in_structure (tags, GST_TYPE_TAG_LIST);

    gst_tag_list_unref (tags);
    gst_tag_list_unref (tags2);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_serialize_nested_structures)
{
  gint i;
  gchar *structure_str;
  GstStructure *structure, *structure2;

  /* *INDENT-OFF* */
  struct
  {
    const gchar *serialized_struct;
    gboolean should_fail;
    const gchar *path_to_bool;
    const gchar *subcaps_str;
  } tests_data[] = {
      {"s, substruct=[sub, is-deepest=true]", FALSE, "substruct"},
      {"s, substruct=(structure) [sub, is-deepest=true]", FALSE, "substruct"},
      {"s, substruct=[sub, is-substruct=true, subsubstruct=[subsub, is-deepest=true]]", FALSE, "substruct/subsubstruct"},
      {"s, substruct=[sub, is-substruct=true, subsubstruct=[subsub, subsubsubstruct=[subsubsub, is-deepest=true]]]", FALSE, "substruct/subsubstruct/subsubsubstruct"},
      {"s, substruct=[sub, an-array={a, b}, subsubstruct=[subsub, a-range=[1,2], a-string=\"this is a \\\"string\\\"\"]]", FALSE, NULL},
      {"s, sub-caps=[nested-caps(some:Feature), is-caps=true; second, caps-structure=true]", FALSE, NULL, "nested-caps(some:Feature), is-caps=true; second, caps-structure=true"},
      {"s, sub-caps=[nested-caps(some:Feature)]", FALSE, NULL, "nested-caps(some:Feature)"},
      {"s, array=(structure){[struct, n=1], [struct, n=2]}"},
      /* Broken structure with substructures */
      {"s, substruct=[sub, is-substruct=true", TRUE},
      {"s, substruct=[sub, is-substruct=true, sub=\"yes]", TRUE},
      {"s, substruct=[sub, a-broken-string=$broken]", TRUE},
      {"s, sub-caps=(int)[nested-caps(some:Feature)]", TRUE},
  };
  /* *INDENT-ON* */

  for (i = 0; i < G_N_ELEMENTS (tests_data); i++) {
    structure = gst_structure_new_from_string (tests_data[i].serialized_struct);
    if (tests_data[i].should_fail) {
      fail_if (structure, "%s not be deserialized",
          tests_data[i].serialized_struct);
      continue;
    }
    fail_unless (structure, "%s could not be deserialized",
        tests_data[i].serialized_struct);
    structure_str = gst_structure_to_string (structure);
    structure2 = gst_structure_new_from_string (structure_str);
    fail_unless (gst_structure_is_equal (structure, structure2));
    g_free (structure_str);

    if (tests_data[i].path_to_bool) {
      const GstStructure *tmpstruct = structure;
      gchar **tmpstrv = g_strsplit (tests_data[i].path_to_bool, "/", -1);
      gint j;

      for (j = 0; tmpstrv[j]; j++) {
        const GValue *v = gst_structure_get_value (tmpstruct, tmpstrv[j]);

        fail_unless (v, "Could not find '%s' in %s", tmpstrv[j],
            gst_structure_to_string (tmpstruct));
        tmpstruct = gst_value_get_structure (v);

        fail_unless (GST_IS_STRUCTURE (tmpstruct));
        if (!tmpstrv[j + 1]) {
          gboolean tmp;

          fail_unless (gst_structure_get_boolean (tmpstruct, "is-deepest", &tmp)
              && tmp);
        }
      }
      g_strfreev (tmpstrv);
    }
    if (tests_data[i].subcaps_str) {
      const GValue *v = gst_structure_get_value (structure, "sub-caps");
      const GstCaps *caps = gst_value_get_caps (v);
      GstCaps *caps2 = gst_caps_from_string (tests_data[i].subcaps_str);

      fail_unless (gst_caps_is_equal (caps, caps2));
      gst_caps_unref (caps2);
    }

    /* Ensure that doing a round trip works as expected */
    structure_str = gst_structure_to_string (structure2);
    gst_structure_free (structure2);
    structure2 = gst_structure_new_from_string (structure_str);
    fail_unless (gst_structure_is_equal (structure, structure2));
    gst_structure_free (structure);
    gst_structure_free (structure2);
    g_free (structure_str);
  }
}

GST_END_TEST;

GST_START_TEST (test_deserialize_deeply_nested_brackets)
{
  /* Trying both a structure and a caps parse for every nested untyped
   * bracketed value made parsing of a failing value exponential in the
   * nesting depth: with 28 nested brackets this takes several minutes
   * without the skip in _priv_gst_value_parse_range_struct_caps (). */
  GValue value = G_VALUE_INIT;
  GString *str = g_string_new ("{");
  guint i;

  for (i = 0; i < 28; i++)
    g_string_append (str, "[s, f=");
  g_string_append (str, "$");
  for (i = 0; i < 28; i++)
    g_string_append (str, "]");
  g_string_append (str, "}");

  g_value_init (&value, GST_TYPE_LIST);
  fail_if (gst_value_deserialize (&value, str->str));
  g_value_unset (&value);
  g_string_free (str, TRUE);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_sample)
{
  GstSample *samp, *samp2;
  gsize buff_len = 8;
  const gchar buff_str[8] = "buf\ndat";
  gchar *buff_val;
  GstBuffer *buff = gst_buffer_new_wrapped (g_strdup (buff_str), buff_len);
  GstCaps *caps = gst_caps_new_simple ("caps", "Int", G_TYPE_INT, 20,
      "String", G_TYPE_STRING, "a string", NULL);
  GstSegment *seg = gst_segment_new ();

  gst_segment_init (seg, GST_FORMAT_DEFAULT);
  fail_unless (gst_segment_do_seek (seg, 1.2, GST_FORMAT_DEFAULT,
          GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET, 20, GST_SEEK_TYPE_SET, 30,
          NULL));
  fail_unless (buff != NULL);
  fail_unless (caps != NULL);
  samp = gst_sample_new (buff, caps, seg,
      gst_structure_new ("structure", "Float", G_TYPE_FLOAT, -2.5, NULL));
  gst_buffer_unref (buff);
  gst_caps_unref (caps);

  samp2 = get_serialize_deserialize_boxed (samp, GST_TYPE_SAMPLE);
  fail_unless (gst_caps_is_equal (gst_sample_get_caps (samp),
          gst_sample_get_caps (samp2)));
  fail_unless (gst_structure_is_equal (gst_sample_get_info (samp),
          gst_sample_get_info (samp2)));
  fail_unless (gst_segment_is_equal (gst_sample_get_segment (samp),
          gst_sample_get_segment (samp2)));

  buff = gst_sample_get_buffer (samp);
  gst_buffer_extract_dup (buff, 0, -1, (gpointer *) & buff_val, &buff_len);
  fail_unless_equals_int (buff_len, 8);
  fail_unless_equals_string (buff_val, buff_str);
  g_free (buff_val);
  buff = gst_sample_get_buffer (samp2);
  gst_buffer_extract_dup (buff, 0, -1, (gpointer *) & buff_val, &buff_len);
  fail_unless_equals_int (buff_len, 8);
  fail_unless_equals_string (buff_val, buff_str);
  g_free (buff_val);

  _test_serialize_deserialize_boxed_in_structure (samp, GST_TYPE_SAMPLE);

  gst_sample_unref (samp);
  gst_sample_unref (samp2);
  gst_segment_free (seg);
}

GST_END_TEST;

GST_START_TEST (test_serialize_deserialize_strv)
{
  GValue v = G_VALUE_INIT;
  g_value_init (&v, G_TYPE_STRV);

  fail_if (gst_value_deserialize (&v, "<"));
  fail_if (gst_value_deserialize (&v, "< foo"));
  fail_if (gst_value_deserialize (&v, "< \"foo"));
  fail_if (gst_value_deserialize (&v, "< \"foo\\"));
  fail_if (gst_value_deserialize (&v, "< \"foo\""));
  fail_if (gst_value_deserialize (&v, "< \"foo\","));

  struct
  {
    const gchar *str;
    const gchar *deserialized[3];
    const gchar *serialized;
  } tests[] = {
    {"", {NULL}, "<>"},
    {"foo", {"foo", NULL}, "<\"foo\">"},
    {"foo ", {"foo ", NULL}, "<\"foo \">"},
    {"foo ,", {"foo ", "", NULL}, "<\"foo \",\"\">"},
    {"foo , ", {"foo ", " ", NULL}, "<\"foo \",\" \">"},
    {"foo,bar", {"foo", "bar", NULL}, "<\"foo\",\"bar\">"},
    {"<>", {NULL}, "<>"},
    {"<\"\">", {"", NULL}, "<\"\">"},
    {"< \" \" > ", {" ", NULL}, "<\" \">"},
    {"<\"foo\",> ", {"foo", NULL}, "<\"foo\">"},
    {"<\"foo\" , > ", {"foo", NULL}, "<\"foo\">"},
    {"<\"foo\",\"bar\"> ", {"foo", "bar", NULL}, "<\"foo\",\"bar\">"},
    {"<\"foo\" , \"bar\"> ", {"foo", "bar", NULL}, "<\"foo\",\"bar\">"},
    {"<\"\\\"\\\\,<>\">", {"\"\\,<>", NULL}, "<\"\\\"\\\\,<>\">"},
  };

  for (int i = 0; i < G_N_ELEMENTS (tests); i++) {
    const gchar *str = tests[i].str;
    const gchar *const *deserialized = tests[i].deserialized;

    /* Deserialize */
    if (!gst_value_deserialize (&v, str))
      fail ("Failed to deserialize %dth '%s'", i, str);
    const gchar *const *strv = g_value_get_boxed (&v);
    if (!g_strv_equal (strv, deserialized)) {
      gchar *strv_str = g_strjoinv (", ", (gchar **) strv);
      gchar *expected_str = g_strjoinv (", ", (gchar **) deserialized);
      fail ("Deserialized %dth '%s' to '%s', expected '%s'", i, str, strv_str,
          expected_str);
    }

    /* Re-serialize */
    gchar *serialized = gst_value_serialize (&v);
    if (!g_str_equal (serialized, tests[i].serialized))
      fail ("Serialized %dth '%s' to '%s', expected '%s'", i, str, serialized,
          tests[i].serialized);
    g_free (serialized);

    g_value_reset (&v);
  }
}

GST_END_TEST;

/* take ownership of @a and @b */
static void
test_hash_value_diff (GValue * a, GValue * b, gboolean compare)
{
  guint hash_a, hash_b;

  if (compare) {
    fail_unless (gst_value_compare (a, a) == GST_VALUE_EQUAL,
        "[%s] value should be equal: \"%s\" \"%s\"",
        G_VALUE_TYPE_NAME (a), gst_value_serialize (a),
        gst_value_serialize (a));
    fail_unless (gst_value_compare (b, b) == GST_VALUE_EQUAL,
        "[%s] value should be equal: \"%s\" \"%s\"", G_VALUE_TYPE_NAME (a),
        gst_value_serialize (b), gst_value_serialize (b));
    fail_unless (gst_value_compare (a, b) != GST_VALUE_EQUAL,
        "[%s] value should be different: \"%s\" \"%s\"", G_VALUE_TYPE_NAME (a),
        gst_value_serialize (a), gst_value_serialize (b));
  }

  fail_unless (gst_value_hash (a, &hash_a),
      "[%s] failed to hash: \"%s\"",
      G_VALUE_TYPE_NAME (a), gst_value_serialize (a));
  fail_unless (gst_value_hash (b, &hash_b),
      "[%s] failed to hash: \"%s\"",
      G_VALUE_TYPE_NAME (b), gst_value_serialize (b));
  fail_unless (hash_a != hash_b,
      "[%s] hash should be different: \"%s\" \"%s\"",
      G_VALUE_TYPE_NAME (a), gst_value_serialize (a), gst_value_serialize (b));

  g_value_unset (a);
  g_value_unset (b);
}

/* take ownership of @a and @b */
static void
test_hash_value_equal (GValue * a, GValue * b, gboolean compare)
{
  guint hash_a, hash_b;

  if (compare) {
    fail_unless (gst_value_compare (a, a) == GST_VALUE_EQUAL,
        "[%s] value should be equal: \"%s\" \"%s\"",
        G_VALUE_TYPE_NAME (a), gst_value_serialize (a),
        gst_value_serialize (a));
    fail_unless (gst_value_compare (b, b) == GST_VALUE_EQUAL,
        "[%s] value should be equal: \"%s\" \"%s\"", G_VALUE_TYPE_NAME (a),
        gst_value_serialize (b), gst_value_serialize (b));
    fail_unless (gst_value_compare (a, b) == GST_VALUE_EQUAL,
        "[%s] value should be equal: \"%s\" \"%s\"", G_VALUE_TYPE_NAME (a),
        gst_value_serialize (a), gst_value_serialize (b));
  }

  fail_unless (gst_value_hash (a, &hash_a),
      "[%s] failed to hash: \"%s\"",
      G_VALUE_TYPE_NAME (a), gst_value_serialize (a));
  fail_unless (gst_value_hash (b, &hash_b),
      "[%s] failed to hash: \"%s\"",
      G_VALUE_TYPE_NAME (b), gst_value_serialize (b));
  fail_unless (hash_a == hash_b,
      "[%s] hash should be equal: \"%s\" \"%s\"",
      G_VALUE_TYPE_NAME (a), gst_value_serialize (a), gst_value_serialize (b));

  g_value_unset (a);
  g_value_unset (b);
}

GST_START_TEST (test_deserialize_bogus_container_cast)
{
  struct
  {
    const gchar *str;
    GType type;
  } tests[] = {
    /* A container type annotation naming a non-list type used to make the
     * list parser dereference unrelated GValue data. Such annotations must
     * be rejected */
    {"{(/str){a}}", GST_TYPE_LIST},
    {"{(/str){a}}", GST_TYPE_UNIQUE_LIST},
    {"<(/str){a}>", GST_TYPE_ARRAY},
    {"{(/int){1}}", GST_TYPE_LIST},
    {"{(/structure){a}}", GST_TYPE_LIST},
    /* g_type_from_name () fallback: a GValueArray is not layout-compatible
     * with GstValueList, its container annotation must be rejected */
    {"{(/GValueArray){1}}", GST_TYPE_LIST},
  };
  const GValue *nested;
  GValue value = { 0 };
  gchar *str;
  int i;

  for (i = 0; i < G_N_ELEMENTS (tests); i++) {
    /* The parser writes into the input string, static strings are not safe */
    str = g_strdup (tests[i].str);

    g_value_init (&value, tests[i].type);
    fail_if (gst_value_deserialize (&value, str),
        "deserializing '%s' should fail on the bogus container annotation",
        tests[i].str);
    g_value_unset (&value);
    g_free (str);
  }

  /* A container annotation naming a list type must still be honoured */
  str = g_strdup ("{(/uniquelist){a}}");
  g_value_init (&value, GST_TYPE_LIST);
  fail_unless (gst_value_deserialize (&value, str));
  fail_unless_equals_int (gst_value_list_get_size (&value), 1);
  nested = gst_value_list_get_value (&value, 0);
  fail_unless (GST_VALUE_HOLDS_UNIQUE_LIST (nested));
  g_value_unset (&value);
  g_free (str);
}

GST_END_TEST;

GST_START_TEST (test_hash)
{
  guint i;
  /* tests where we can rely on gst_value_deserialize() to set GValue */
  struct HashTest
  {
    GType gtype;
    const gchar *a;
    const gchar *b;
    gboolean compare;
  };

  /* check that a and b are different */
  struct HashTest tests_diff[] = {
    {G_TYPE_INT, "1", "2", TRUE},
    {G_TYPE_INT64, "1", "2", TRUE},
    {G_TYPE_LONG, "1", "2", TRUE},
    {G_TYPE_UINT, "1", "2", TRUE},
    {G_TYPE_UINT64, "1", "2", TRUE},
    {G_TYPE_ULONG, "1", "2", TRUE},
    {G_TYPE_UCHAR, "1", "2", TRUE},
    {G_TYPE_GTYPE, "gint", "gint64", TRUE},
    {G_TYPE_DOUBLE, "1.0", "2.0", TRUE},
    {G_TYPE_FLOAT, "1.0", "2.0", TRUE},
    {G_TYPE_STRING, "a", "b", TRUE},
    {G_TYPE_BOOLEAN, "TRUE", "FALSE", TRUE},
    {GST_TYPE_BUFFER, "ab", "abcd", TRUE},
    /* only difference is the buffer content */
    {GST_TYPE_SAMPLE,
          "6275660a64617400:Y2FwcywgSW50PShpbnQpMjAsIFN0cmluZz0oc3RyaW5nKSJhXCBzdHJpbmciAA__:c2VnbWVudCwgZmxhZ3M9KEdzdFNlZ21lbnRGbGFncylHU1RfU0VHTUVOVF9GTEFHX1JFU0VULCByYXRlPShkb3VibGUpMS4yLCBhcHBsaWVkLXJhdGU9KGRvdWJsZSkxLCBmb3JtYXQ9KEdzdEZvcm1hdClkZWZhdWx0LCBiYXNlPShndWludDY0KTAsIG9mZnNldD0oZ3VpbnQ2NCkwLCBzdGFydD0oZ3VpbnQ2NCkyMCwgc3RvcD0oZ3VpbnQ2NCkzMCwgdGltZT0oZ3VpbnQ2NCkyMCwgcG9zaXRpb249KGd1aW50NjQpMjAsIGR1cmF0aW9uPShndWludDY0KTE4NDQ2NzQ0MDczNzA5NTUxNjE1OwA_:c3RydWN0dXJlLCBGbG9hdD0oZmxvYXQpLTIuNTsA",
          "4255460a44415400:Y2FwcywgSW50PShpbnQpMjAsIFN0cmluZz0oc3RyaW5nKSJhXCBzdHJpbmciAA__:c2VnbWVudCwgZmxhZ3M9KEdzdFNlZ21lbnRGbGFncylHU1RfU0VHTUVOVF9GTEFHX1JFU0VULCByYXRlPShkb3VibGUpMS4yLCBhcHBsaWVkLXJhdGU9KGRvdWJsZSkxLCBmb3JtYXQ9KEdzdEZvcm1hdClkZWZhdWx0LCBiYXNlPShndWludDY0KTAsIG9mZnNldD0oZ3VpbnQ2NCkwLCBzdGFydD0oZ3VpbnQ2NCkyMCwgc3RvcD0oZ3VpbnQ2NCkzMCwgdGltZT0oZ3VpbnQ2NCkyMCwgcG9zaXRpb249KGd1aW50NjQpMjAsIGR1cmF0aW9uPShndWludDY0KTE4NDQ2NzQ0MDczNzA5NTUxNjE1OwA_:c3RydWN0dXJlLCBGbG9hdD0oZmxvYXQpLTIuNTsA",
        TRUE},
    {GST_TYPE_FRACTION, "1/3", "3/1", TRUE},
    {GST_TYPE_STRUCTURE, "video/x-raw", "audio/x-raw", TRUE},
    {GST_TYPE_STRUCTURE, "video/x-raw,width=1920", "video/x-raw,width=800",
        TRUE},
    {GST_TYPE_CAPS, "video/x-raw", "audio/x-raw", TRUE},
    {GST_TYPE_CAPS, "video/x-raw,width=1920", "video/x-raw,width=800", TRUE},
    {GST_TYPE_CAPS, "video/x-raw", "video/x-raw(memory:DMABuf)", TRUE},
    {GST_TYPE_CAPS, "ANY", "EMPTY", TRUE},
    {GST_TYPE_TAG_LIST, "taglist, title=(string)Title, artist=(string)Artist",
        "taglist, title=(string)Title2, artist=(string)Artist", TRUE},
    {G_TYPE_DATE, "1984-11-30", "1985-11-30", TRUE},
    {G_TYPE_DATE_TIME, "2011-06-23T07:40:10Z", "2011-06-23T07:40:11Z", TRUE},
    {GST_TYPE_DATE_TIME, "2011-06-23T07:40:10Z", "2011-06-23T07:40:11Z",
        TRUE},
    {G_TYPE_BYTES, "YQ==", "Yg==", TRUE},
    {GST_TYPE_BITMASK, "0xaa", "0xbb", TRUE},
    {GST_TYPE_SEEK_FLAGS, "+flush", "+flush+trickmode/trickmode-no-audio",
        TRUE},
    {GST_TYPE_LIST, "{1, 2}", "{1, 3}", TRUE},
    {GST_TYPE_CAPS_FEATURES, "memory:DMABuf", "memory:GLMemory", FALSE},
    {GST_TYPE_CAPS_FEATURES, "ANY", "", FALSE},
  };

  /* check that a and b are equal */
  struct HashTest tests_equal[] = {
    /* structures fields are not ordered */
    {GST_TYPE_STRUCTURE, "video/x-raw,width=1920,height=1080",
        "video/x-raw,height=1080,width=1920", TRUE},
    /* fixed and unfixed caps are not ordered */
    {GST_TYPE_CAPS, "video/x-raw; audio/x-raw", "audio/x-raw; video/x-raw",
        TRUE},
    {GST_TYPE_CAPS,
          "video/x-raw,format=NV12,width=[1, 100]; video/x-raw,format=GREY8,width=[1, 100]",
          "video/x-raw,format=GREY8,width=[1, 100]; video/x-raw,format=NV12,width=[1, 100]",
        TRUE},
    {GST_TYPE_LIST, "{1, 2}", "{2, 1}", TRUE},
    {GST_TYPE_LIST, "{1, 2}", "{2, 1}", TRUE},
    /* caps features are not ordered */
    {GST_TYPE_CAPS_FEATURES, "memory:DMABuf, memory:GLMemory",
        "memory:GLMemory, memory:DMABuf", FALSE},
    /* same actual fraction have the same hash */
    {GST_TYPE_FRACTION, "1/2", "2/4", TRUE},
  };

  for (i = 0; i < G_N_ELEMENTS (tests_diff); i++) {
    GValue a = G_VALUE_INIT;
    GValue b = G_VALUE_INIT;

    g_value_init (&a, tests_diff[i].gtype);
    fail_unless (gst_value_deserialize (&a, tests_diff[i].a),
        "[%s] could not deserialize %s", g_type_name (tests_diff[i].gtype),
        tests_diff[i].a);
    g_value_init (&b, tests_diff[i].gtype);
    fail_unless (gst_value_deserialize (&b, tests_diff[i].b),
        "[%s] could not deserialize %s", g_type_name (tests_diff[i].gtype),
        tests_diff[i].b);

    test_hash_value_diff (&a, &b, tests_diff[i].compare);
  }

  for (i = 0; i < G_N_ELEMENTS (tests_equal); i++) {
    GValue a = G_VALUE_INIT;
    GValue b = G_VALUE_INIT;

    g_value_init (&a, tests_equal[i].gtype);
    fail_unless (gst_value_deserialize (&a, tests_equal[i].a),
        "[%s] could not deserialize %s", g_type_name (tests_equal[i].gtype),
        tests_equal[i].a);
    g_value_init (&b, tests_equal[i].gtype);
    fail_unless (gst_value_deserialize (&b, tests_equal[i].b),
        "[%s] could not deserialize %s", g_type_name (tests_equal[i].gtype),
        tests_equal[i].b);

    test_hash_value_equal (&a, &b, tests_equal[i].compare);
  }

  /* tests for types not implementing deserialize */
  {
    GValue a = G_VALUE_INIT;
    GValue b = G_VALUE_INIT;
    GValue v = G_VALUE_INIT;
    GValueArray *array;

    /* int range */
    g_value_init (&a, GST_TYPE_INT_RANGE);
    g_value_init (&b, GST_TYPE_INT_RANGE);
    gst_value_set_int_range (&a, 0, 2);
    gst_value_set_int_range (&b, 0, 3);
    test_hash_value_diff (&a, &b, TRUE);

    /* int range with step */
    g_value_init (&a, GST_TYPE_INT_RANGE);
    g_value_init (&b, GST_TYPE_INT_RANGE);
    gst_value_set_int_range_step (&a, 0, 12, 2);
    gst_value_set_int_range_step (&b, 0, 12, 4);
    test_hash_value_diff (&a, &b, TRUE);

    /* int64 range */
    g_value_init (&a, GST_TYPE_INT64_RANGE);
    g_value_init (&b, GST_TYPE_INT64_RANGE);
    gst_value_set_int64_range (&a, 0, 2);
    gst_value_set_int64_range (&b, 0, 3);
    test_hash_value_diff (&a, &b, TRUE);

    /* int64 range with step */
    g_value_init (&a, GST_TYPE_INT64_RANGE);
    g_value_init (&b, GST_TYPE_INT64_RANGE);
    gst_value_set_int64_range_step (&a, 0, 12, 2);
    gst_value_set_int64_range_step (&b, 0, 12, 4);
    test_hash_value_diff (&a, &b, TRUE);

    /* double range */
    g_value_init (&a, GST_TYPE_DOUBLE_RANGE);
    g_value_init (&b, GST_TYPE_DOUBLE_RANGE);
    gst_value_set_double_range (&a, 0, 12);
    gst_value_set_double_range (&b, 0, 13);
    test_hash_value_diff (&a, &b, TRUE);

    /* enum */
    static const GEnumValue test_enum_vals[] = {
      {0, "Badger", "badger"},
      {1, "Mushroom", "mushroom"},
      {0, NULL, NULL},
    };
    GType test_enum_type =
        g_enum_register_static ("GstTestEnum", test_enum_vals);
    g_value_init (&a, test_enum_type);
    g_value_set_enum (&a, 0);
    g_value_init (&b, test_enum_type);
    g_value_set_enum (&b, 1);
    test_hash_value_diff (&a, &b, TRUE);

    /* flags */
    static const GFlagsValue test_flags_vals[] = {
      {0, "Badger", "badger"},
      {1, "Mushroom", "mushroom"},
      {0, NULL, NULL},
    };
    GType test_flags_type =
        g_flags_register_static ("GstTestFlags", test_flags_vals);
    g_value_init (&a, test_flags_type);
    g_value_set_flags (&a, 0);
    g_value_init (&b, test_flags_type);
    g_value_set_flags (&b, 1);
    test_hash_value_diff (&a, &b, TRUE);

    /* value array */
    setup_test_value_array (&a);
    setup_test_value_array (&b);
    GValueArray *arr = g_value_get_boxed (&b);
    g_value_init (&v, G_TYPE_INT);
    g_value_set_int (&v, 4);
    g_value_array_append (arr, &v);
    test_hash_value_diff (&a, &b, TRUE);
    g_value_unset (&v);

    g_value_init (&v, G_TYPE_INT);
    g_value_init (&a, G_TYPE_VALUE_ARRAY);
    array = g_value_array_new (2);
    g_value_set_int (&v, 1);
    g_value_array_append (array, &v);
    g_value_set_int (&v, 2);
    g_value_array_append (array, &v);
    g_value_take_boxed (&a, array);
    array = g_value_array_new (2);
    g_value_init (&b, G_TYPE_VALUE_ARRAY);
    g_value_set_int (&v, 2);
    g_value_array_append (array, &v);
    g_value_set_int (&v, 1);
    g_value_array_append (array, &v);
    g_value_take_boxed (&b, array);
    test_hash_value_diff (&a, &b, TRUE);
    g_value_unset (&v);

    /* fraction range */
    g_value_init (&a, GST_TYPE_FRACTION_RANGE);
    g_value_init (&b, GST_TYPE_FRACTION_RANGE);
    gst_value_set_fraction_range_full (&a, 1, 5, 4, 5);
    gst_value_set_fraction_range_full (&a, 2, 5, 4, 5);
    test_hash_value_diff (&a, &b, TRUE);

    /* objet */
    GstBufferPool *obj_a = gst_buffer_pool_new ();
    GstBufferPool *obj_b = gst_buffer_pool_new ();
    g_value_init (&a, G_TYPE_OBJECT);
    g_value_take_object (&a, obj_a);
    g_value_init (&b, G_TYPE_OBJECT);
    g_value_take_object (&b, obj_b);
    test_hash_value_diff (&a, &b, TRUE);

    /* value array */
    g_value_init (&a, GST_TYPE_ARRAY);
    g_value_init (&v, G_TYPE_INT);
    g_value_set_int (&v, 1);
    gst_value_array_append_value (&a, &v);
    g_value_set_int (&v, 2);
    gst_value_array_append_value (&a, &v);
    g_value_init (&b, GST_TYPE_ARRAY);
    g_value_set_int (&v, 2);
    gst_value_array_append_value (&b, &v);
    g_value_set_int (&v, 2);
    gst_value_array_append_value (&b, &v);
    test_hash_value_diff (&a, &b, TRUE);
    g_value_unset (&v);

    /* AllocationParams */
    GstAllocationParams params_a = { 0 }, params_b;
    params_a.flags = 0;
    params_a.align = 1;
    params_a.prefix = 2;
    params_a.padding = 3;
    params_b = params_a;
    params_b.padding = 4;
    g_value_init (&a, GST_TYPE_ALLOCATION_PARAMS);
    g_value_set_boxed (&a, &params_a);
    g_value_init (&b, GST_TYPE_ALLOCATION_PARAMS);
    g_value_set_boxed (&b, &params_b);
    test_hash_value_diff (&a, &b, TRUE);

    /* float NaN */
    g_value_init (&a, G_TYPE_FLOAT);
    g_value_set_float (&a, NAN);
    g_value_init (&b, G_TYPE_FLOAT);
    g_value_set_float (&b, 0);
    test_hash_value_diff (&a, &b, FALSE);
  }

  /* types with specific compare function */
  {
    GValue a = G_VALUE_INIT;
    GValue b = G_VALUE_INIT;

    GstSegment seg_a, seg_b;
    gst_segment_init (&seg_a, GST_FORMAT_DEFAULT);
    fail_unless (gst_segment_do_seek (&seg_a, 1.2, GST_FORMAT_DEFAULT,
            GST_SEEK_FLAG_FLUSH, GST_SEEK_TYPE_SET, 20, GST_SEEK_TYPE_SET, 30,
            NULL));
    seg_b = seg_a;
    seg_b.rate = 1.0;
    fail_unless (!gst_segment_is_equal (&seg_a, &seg_b));
    g_value_init (&a, GST_TYPE_SEGMENT);
    g_value_set_boxed (&a, &seg_a);
    g_value_init (&b, GST_TYPE_SEGMENT);
    g_value_set_boxed (&b, &seg_b);
    test_hash_value_diff (&a, &b, FALSE);

    g_value_init (&a, G_TYPE_STRV);
    fail_unless (gst_value_deserialize (&a, "<\"foo\",\"bar\">"));
    g_value_init (&b, G_TYPE_STRV);
    fail_unless (gst_value_deserialize (&b, "<\"bar\",\"foo\">"));
    fail_unless (!g_strv_equal (g_value_get_boxed (&a),
            g_value_get_boxed (&b)));
    test_hash_value_diff (&a, &b, FALSE);
  }

  // gst_value_compare() special cases
  {
    GValue a = G_VALUE_INIT;
    GValue b = G_VALUE_INIT;
    GValue v = G_VALUE_INIT;

    /* { 1 } and 1 are considered as equals */
    g_value_init (&a, GST_TYPE_LIST);
    fail_unless (gst_value_deserialize (&a, "{ 1 }"));
    g_value_init (&b, G_TYPE_INT);
    fail_unless (gst_value_deserialize (&b, "1"));
    test_hash_value_equal (&a, &b, TRUE);

    /* list and range are considered as equal if they contain the same set of elements */
    g_value_init (&a, GST_TYPE_LIST);
    fail_unless (gst_value_deserialize (&a, "{ 1, 2 }"));
    g_value_init (&b, GST_TYPE_INT_RANGE);
    gst_value_set_int_range (&b, 1, 2);
    test_hash_value_equal (&a, &b, TRUE);

    /* same set with steps */
    g_value_init (&a, GST_TYPE_LIST);
    fail_unless (gst_value_deserialize (&a, "{ 2, 4, 6, 8 }"));
    g_value_init (&b, GST_TYPE_INT_RANGE);
    gst_value_set_int_range_step (&b, 2, 8, 2);
    test_hash_value_equal (&a, &b, TRUE);

    /* different step */
    g_value_init (&a, GST_TYPE_LIST);
    fail_unless (gst_value_deserialize (&a, "{ 1, 3 }"));
    g_value_init (&b, GST_TYPE_INT_RANGE);
    gst_value_set_int_range (&b, 1, 3);
    test_hash_value_diff (&a, &b, TRUE);

    /* same for int64 range */
    g_value_init (&a, GST_TYPE_LIST);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 1);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 2);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&b, GST_TYPE_INT64_RANGE);
    gst_value_set_int64_range (&b, 1, 2);
    test_hash_value_equal (&a, &b, TRUE);

    g_value_init (&a, GST_TYPE_LIST);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 2);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 4);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 6);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 8);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&b, GST_TYPE_INT64_RANGE);
    gst_value_set_int64_range_step (&b, 2, 8, 2);
    test_hash_value_equal (&a, &b, TRUE);

    g_value_init (&a, GST_TYPE_LIST);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 1);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&v, G_TYPE_INT64);
    g_value_set_int64 (&v, 3);
    gst_value_list_append_and_take_value (&a, &v);
    g_value_init (&b, GST_TYPE_INT64_RANGE);
    gst_value_set_int64_range (&b, 1, 3);
    test_hash_value_diff (&a, &b, TRUE);
  }
}

GST_END_TEST;

static Suite *
gst_value_suite (void)
{
  Suite *s = suite_create ("GstValue");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_deserialize_buffer);
  tcase_add_test (tc_chain, test_serialize_buffer);
  tcase_add_test (tc_chain, test_deserialize_gint);
  tcase_add_test (tc_chain, test_deserialize_gint_failures);
  tcase_add_test (tc_chain, test_deserialize_unterminated_string_failures);
  tcase_add_test (tc_chain, test_deserialize_list_element_failures);
  tcase_add_test (tc_chain, test_deserialize_guint);
  tcase_add_test (tc_chain, test_deserialize_guint_failures);
  tcase_add_test (tc_chain, test_deserialize_gint64);
  tcase_add_test (tc_chain, test_deserialize_guint64);
  tcase_add_test (tc_chain, test_deserialize_guchar);
  tcase_add_test (tc_chain, test_deserialize_gstfraction);
  tcase_add_test (tc_chain, test_deserialize_gtype);
  tcase_add_test (tc_chain, test_deserialize_gtype_failures);
  tcase_add_test (tc_chain, test_deserialize_bitmask);
  tcase_add_test (tc_chain, test_deserialize_array);
  tcase_add_test (tc_chain, test_deserialize_set);
  tcase_add_test (tc_chain, test_deserialize_mixed_type_list_failures);
  tcase_add_test (tc_chain, test_deserialize_caps_mixed_type_list);
  tcase_add_test (tc_chain, test_deserialize_invalid_structure_name);
  tcase_add_test (tc_chain, test_deserialize_homogeneous_list_ok);
  tcase_add_test (tc_chain, test_compare_list_with_fraction_range);
  tcase_add_test (tc_chain, test_deserialize_caps_in_set_in_caps);
  tcase_add_test (tc_chain, test_serialize_flags);
  tcase_add_test (tc_chain, test_serialize_flags_invalid);
  tcase_add_test (tc_chain, test_deserialize_flags);
  tcase_add_test (tc_chain, test_serialize_deserialize_format_enum);
  tcase_add_test (tc_chain, test_serialize_deserialize_value_array);
  tcase_add_test (tc_chain, test_serialize_deserialize_set);
  tcase_add_test (tc_chain, test_string);
  tcase_add_test (tc_chain, test_deserialize_string);
  tcase_add_test (tc_chain, test_value_compare);
  tcase_add_test (tc_chain, test_value_intersect);
  tcase_add_test (tc_chain, test_value_subtract_int);
  tcase_add_test (tc_chain, test_value_subtract_int64);
  tcase_add_test (tc_chain, test_value_subtract_double);
  tcase_add_test (tc_chain, test_value_subtract_fraction);
  tcase_add_test (tc_chain, test_value_subtract_fraction_range);
  tcase_add_test (tc_chain, test_value_subtract_fraction_list);
  tcase_add_test (tc_chain, test_value_subtract_sets);
  tcase_add_test (tc_chain, test_value_is_subset_general_cases);
  tcase_add_test (tc_chain, test_value_is_subset_not_fixed);
  tcase_add_test (tc_chain, test_value_is_subset_fixed_array);
  tcase_add_test (tc_chain, test_value_is_subset_array_length);
  tcase_add_test (tc_chain, test_value_unique_list_subset_intersect_consistent);
  tcase_add_test (tc_chain, test_value_unique_list_fixed);
  tcase_add_test (tc_chain, test_value_unique_list_exact_group);
  tcase_add_test (tc_chain, test_value_unique_list_compare_hash);
  tcase_add_test (tc_chain, test_value_unique_list_fixate);
  tcase_add_test (tc_chain, test_value_unique_list_subtract);
  tcase_add_test (tc_chain, test_value_set_concat);
  tcase_add_test (tc_chain, test_value_union_on_set);
  tcase_add_test (tc_chain, test_date);
  tcase_add_test (tc_chain, test_date_time);
  tcase_add_test (tc_chain, test_fraction_range);
  tcase_add_test (tc_chain, test_serialize_deserialize_caps);
  tcase_add_test (tc_chain, test_compare_caps);
  tcase_add_test (tc_chain, test_int_range);
  tcase_add_test (tc_chain, test_int64_range);
  tcase_add_test (tc_chain, test_serialize_int64_range);
  tcase_add_test (tc_chain, test_deserialize_int_range);
  tcase_add_test (tc_chain, test_stepped_range_collection);
  tcase_add_test (tc_chain, test_stepped_int_range_parsing);
  tcase_add_test (tc_chain, test_stepped_int_range_ops);
  tcase_add_test (tc_chain, test_flagset);
  tcase_add_test (tc_chain, test_structure_basic);
  tcase_add_test (tc_chain, test_structure_single_ops);
  tcase_add_test (tc_chain, test_structure_ops);
  tcase_add_test (tc_chain, test_serialize_deserialize_structure);
  tcase_add_test (tc_chain, test_transform_array);
  tcase_add_test (tc_chain, test_transform_list);
  tcase_add_test (tc_chain, test_transform_array_to_string);
  tcase_add_test (tc_chain, test_serialize_null_array);
  tcase_add_test (tc_chain, test_transform_null_array_to_string);
  tcase_add_test (tc_chain, test_transform_list_to_string);
  tcase_add_test (tc_chain, test_deserialize_with_pspec);
  tcase_add_test (tc_chain, test_deserialize_serialize_nested_structures);
  tcase_add_test (tc_chain, test_deserialize_deeply_nested_brackets);
  tcase_add_test (tc_chain, test_serialize_deserialize_segment);
  tcase_add_test (tc_chain, test_serialize_deserialize_caps_features);
  tcase_add_test (tc_chain, test_serialize_deserialize_tag_list);
  tcase_add_test (tc_chain, test_serialize_deserialize_sample);
  tcase_add_test (tc_chain, test_serialize_deserialize_strv);
  tcase_add_test (tc_chain, test_deserialize_bogus_container_cast);
  tcase_add_test (tc_chain, test_hash);

  return s;
}

GST_CHECK_MAIN (gst_value);

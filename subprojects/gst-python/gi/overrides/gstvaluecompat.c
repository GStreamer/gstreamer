/* GStreamer
 * Copyright (C) <2003> David A. Schleef <ds@schleef.org>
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

/* Copied verbatim from subprojects/gstreamer/gst/gstvalue.c
 * (gst_value_list_or_array_are_compatible), using public gst_value_*
 * accessors in place of the internal VALUE_LIST_SIZE / VALUE_LIST_GET_VALUE
 * macros.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include "gstvaluecompat.h"

static guint
value_list_size (const GValue * value)
{
  if (GST_VALUE_HOLDS_LIST (value))
    return gst_value_list_get_size (value);
  if (GST_VALUE_HOLDS_ARRAY (value))
    return gst_value_array_get_size (value);
  return gst_value_unique_list_get_size (value);
}

static const GValue *
value_list_get_value (const GValue * value, guint index)
{
  if (GST_VALUE_HOLDS_LIST (value))
    return gst_value_list_get_value (value, index);
  if (GST_VALUE_HOLDS_ARRAY (value))
    return gst_value_array_get_value (value, index);
  return gst_value_unique_list_get_value (value, index);
}

#define VALUE_LIST_SIZE(v) value_list_size (v)
#define VALUE_LIST_GET_VALUE(v, i) value_list_get_value (v, i)

static gboolean
gst_value_list_or_array_get_basic_type (const GValue * value, GType * type)
{
  if (G_UNLIKELY (value == NULL))
    return FALSE;

  if (GST_VALUE_HOLDS_LIST (value) || GST_VALUE_HOLDS_ARRAY (value) ||
      GST_VALUE_HOLDS_UNIQUE_LIST (value)) {
    if (VALUE_LIST_SIZE (value) == 0)
      return FALSE;
    return gst_value_list_or_array_get_basic_type (VALUE_LIST_GET_VALUE (value,
            0), type);
  }

  *type = G_VALUE_TYPE (value);

  return TRUE;
}

#define IS_RANGE_COMPAT(type1,type2,t1,t2) \
  (((t1) == (type1) && (t2) == (type2)) || ((t2) == (type1) && (t1) == (type2)))

gboolean
gi_gst_value_list_or_array_are_compatible (const GValue * value1,
    const GValue * value2)
{
  GType basic_type1, basic_type2;

  /* empty or same type is OK */
  if (!gst_value_list_or_array_get_basic_type (value1, &basic_type1) ||
      !gst_value_list_or_array_get_basic_type (value2, &basic_type2) ||
      basic_type1 == basic_type2)
    return TRUE;

  /* ranges are distinct types for each bound type... */
  if (IS_RANGE_COMPAT (G_TYPE_INT, GST_TYPE_INT_RANGE, basic_type1,
          basic_type2))
    return TRUE;
  if (IS_RANGE_COMPAT (G_TYPE_INT64, GST_TYPE_INT64_RANGE, basic_type1,
          basic_type2))
    return TRUE;
  if (IS_RANGE_COMPAT (G_TYPE_DOUBLE, GST_TYPE_DOUBLE_RANGE, basic_type1,
          basic_type2))
    return TRUE;
  if (IS_RANGE_COMPAT (GST_TYPE_FRACTION, GST_TYPE_FRACTION_RANGE, basic_type1,
          basic_type2))
    return TRUE;

  return FALSE;
}

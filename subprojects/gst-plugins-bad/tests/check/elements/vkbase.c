/* GStreamer
 *
 * helpers shared by the unit tests of the Vulkan elements
 * Copyright (C) 2026 Igalia, S.L.
 *     Author: Stéphane Cerveau <scerveau@igalia.com>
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

#include <gst/check/check.h>
#include <gst/check/gstharness.h>
#include <gst/vulkan/vulkan.h>

static inline gboolean
vulkan_check_element_available (const gchar * element_name)
{
  GstElementFactory *factory = gst_element_factory_find (element_name);

  if (!factory) {
    GST_WARNING ("%s is not available", element_name);
    return FALSE;
  }

  gst_object_unref (factory);
  return TRUE;
}

typedef void (*VulkanProfileFunc) (const GValue * profile);

/* Calls @func, if not NULL, for each profile of the src pad template of
 * @element_name. Returns FALSE if the encoder is not available or advertises
 * no profile. */
static inline gboolean
vulkan_check_enc_available (const gchar * element_name, VulkanProfileFunc func)
{
  GstElement *encoder;
  GstPadTemplate *tmpl;
  GstCaps *caps;
  const GValue *profiles;

  encoder = gst_element_factory_make (element_name, NULL);
  if (!encoder) {
    GST_WARNING ("%s is not available", element_name);
    return FALSE;
  }

  tmpl = gst_element_class_get_pad_template (GST_ELEMENT_GET_CLASS (encoder),
      "src");
  caps = gst_pad_template_get_caps (tmpl);
  profiles = gst_structure_get_value (gst_caps_get_structure (caps, 0),
      "profile");

  if (func && profiles && G_VALUE_HOLDS_STRING (profiles)) {
    func (profiles);
  } else if (func && profiles && GST_VALUE_HOLDS_LIST (profiles)) {
    for (guint i = 0; i < gst_value_list_get_size (profiles); i++)
      func (gst_value_list_get_value (profiles, i));
  }

  gst_caps_unref (caps);
  gst_object_unref (encoder);

  return profiles != NULL;
}

/* The element must answer a GstVulkanQueue context query with a queue of a
 * family supporting @expected_flags. */
static inline void
vulkan_check_queue_context_query_answered (const gchar * element_name,
    VkQueueFlags expected_flags)
{
  GstHarness *h = gst_harness_new (element_name);
  GstQuery *query = gst_query_new_context (GST_VULKAN_QUEUE_CONTEXT_TYPE_STR);
  GstContext *context = NULL;
  GstVulkanQueue *queue = NULL;
  GstVulkanPhysicalDevice *gpu;

  fail_unless (gst_pad_peer_query (h->sinkpad, query));
  gst_query_parse_context (query, &context);
  fail_unless (context != NULL);
  fail_unless (gst_context_get_vulkan_queue (context, &queue));
  fail_unless (queue != NULL);

  gpu = queue->device->physical_device;
  fail_unless ((gpu->queue_family_props[queue->family].queueFlags
          & expected_flags) == expected_flags);

  gst_object_unref (queue);
  gst_query_unref (query);
  gst_harness_teardown (h);
}

/* a context type no element answers */
#define VULKAN_TEST_UNKNOWN_CONTEXT_TYPE "gst.vulkan.test.unknown"

struct ContextQueryCount
{
  const gchar *context_type;
  guint n_queries;
};

static GstPadProbeReturn
_count_context_query (GstPad * pad, GstPadProbeInfo * info, gpointer user_data)
{
  GstQuery *query = GST_PAD_PROBE_INFO_QUERY (info);
  struct ContextQueryCount *count = user_data;
  const gchar *type;

  if (GST_QUERY_TYPE (query) != GST_QUERY_CONTEXT)
    return GST_PAD_PROBE_OK;

  gst_query_parse_context_type (query, &type);
  if (g_strcmp0 (type, count->context_type) == 0)
    count->n_queries++;

  return GST_PAD_PROBE_OK;
}

/* @from is the harness pad sending the query, @to the harness pad on the other
 * side of the element */
static inline void
_check_context_query_forwarded (GstPad * from, GstPad * to,
    GstPadProbeType probe_type, const gchar * context_type)
{
  struct ContextQueryCount count = { context_type, 0 };
  GstQuery *query;
  gulong probe_id;

  probe_id = gst_pad_add_probe (to, probe_type, _count_context_query, &count,
      NULL);

  query = gst_query_new_context (context_type);
  fail_if (gst_pad_peer_query (from, query));
  gst_query_unref (query);

  fail_unless_equals_int (count.n_queries, 1);

  gst_pad_remove_probe (to, probe_id);
}

/* The element must not answer a @context_type context query itself and must
 * pass it on to the other side, in both directions. */
static inline void
vulkan_check_context_query_forwarded (const gchar * element_name,
    const gchar * context_type)
{
  GstHarness *h = gst_harness_new (element_name);

  _check_context_query_forwarded (h->sinkpad, h->srcpad,
      GST_PAD_PROBE_TYPE_QUERY_UPSTREAM, context_type);
  _check_context_query_forwarded (h->srcpad, h->sinkpad,
      GST_PAD_PROBE_TYPE_QUERY_DOWNSTREAM, context_type);

  gst_harness_teardown (h);
}

/*
 * GStreamer
 * Copyright (C) 2015 Matthew Waters <matthew@centricular.com>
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

#include "gstvkutils.h"
#include "gstvkformat-private.h"
#include "gstvkphysicaldevice-private.h"
#include "gstvkrequestedextensions.h"

/**
 * SECTION:vkutils
 * @title: Vulkan Utils
 * @short_description: Vulkan utilities
 * @see_also: #GstVulkanInstance, #GstVulkanDevice
 */

GST_DEBUG_CATEGORY_STATIC (GST_CAT_CONTEXT);

static void
_init_context_debug (void)
{
#ifndef GST_DISABLE_GST_DEBUG
  static gsize _init = 0;

  if (g_once_init_enter (&_init)) {
    GST_DEBUG_CATEGORY_GET (GST_CAT_CONTEXT, "GST_CONTEXT");
    g_once_init_leave (&_init, 1);
  }
#endif
}

static gboolean
_vk_pad_query (const GValue * item, GValue * value, gpointer user_data)
{
  GstPad *pad = g_value_get_object (item);
  GstQuery *query = user_data;
  gboolean res;

  _init_context_debug ();

  res = gst_pad_peer_query (pad, query);

  if (res) {
    g_value_set_boolean (value, TRUE);
    return FALSE;
  }

  GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, pad, "pad peer query failed");
  return TRUE;
}

/**
 * gst_vulkan_run_query:
 * @element: a #GstElement
 * @query: the #GstQuery to perform
 * @direction: the #GstPadDirection to perform query on
 *
 * Returns: whether @query was answered successfully
 *
 * Since: 1.18
 */
gboolean
gst_vulkan_run_query (GstElement * element, GstQuery * query,
    GstPadDirection direction)
{
  GstIterator *it;
  GstIteratorFoldFunction func = _vk_pad_query;
  GValue res = { 0 };

  g_value_init (&res, G_TYPE_BOOLEAN);
  g_value_set_boolean (&res, FALSE);

  /* Ask neighbor */
  if (direction == GST_PAD_SRC)
    it = gst_element_iterate_src_pads (element);
  else
    it = gst_element_iterate_sink_pads (element);

  while (gst_iterator_fold (it, func, &res, query) == GST_ITERATOR_RESYNC)
    gst_iterator_resync (it);

  gst_iterator_free (it);

  return g_value_get_boolean (&res);
}

static GstQuery *
_vulkan_local_context_query (GstElement * element,
    const gchar * context_type, gboolean set_context)
{
  GstQuery *query;
  GstContext *ctxt;

  _init_context_debug ();

  /*  2a) Query downstream with GST_QUERY_CONTEXT for the context and
   *      check if downstream already has a context of the specific type
   *  2b) Query upstream as above.
   */
  query = gst_query_new_context (context_type);
  if (gst_vulkan_run_query (element, query, GST_PAD_SRC)) {
    gst_query_parse_context (query, &ctxt);
    GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
        "found context (%p) in downstream query", ctxt);
    if (set_context)
      gst_element_set_context (element, ctxt);
  } else if (gst_vulkan_run_query (element, query, GST_PAD_SINK)) {
    gst_query_parse_context (query, &ctxt);
    GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
        "found context (%p) in upstream query", ctxt);
    if (set_context)
      gst_element_set_context (element, ctxt);
  } else {
    gst_query_unref (query);
    query = NULL;
  }

  return query;
}

/**
 * gst_vulkan_global_context_query:
 * @element: a #GstElement
 * @context_type: the context type to query for
 *
 * Performs the steps necessary for executing a context query including
 * posting a message for the application to respond.
 *
 * Since: 1.18
 */
void
gst_vulkan_global_context_query (GstElement * element,
    const gchar * context_type)
{
  GstQuery *query;
  GstMessage *msg;

  if ((query = _vulkan_local_context_query (element, context_type, TRUE))) {
    gst_query_unref (query);
    return;
  }

  /* 3) Post a GST_MESSAGE_NEED_CONTEXT message on the bus with
   *    the required context type and afterwards check if a
   *    usable context was set now as in 1). The message could
   *    be handled by the parent bins of the element and the
   *    application.
   */
  GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
      "posting need context message");
  msg = gst_message_new_need_context (GST_OBJECT_CAST (element), context_type);
  gst_element_post_message (element, msg);

  /*
   * Whomever responds to the need-context message performs a
   * GstElement::set_context() with the required context in which the element
   * is required to update the display_ptr or call gst_vulkan_handle_set_context().
   */
}

/**
 * gst_vulkan_local_context_query:
 * @element: a #GstElement
 * @context_type: the context type to query for
 *
 * Performs the steps necessary for executing a context query between only
 * other elements in the pipeline
 *
 * Since: 1.18
 */
GstQuery *
gst_vulkan_local_context_query (GstElement * element,
    const gchar * context_type)
{
  return _vulkan_local_context_query (element, context_type, FALSE);
}

static void
_vk_display_context_query (GstElement * element,
    GstVulkanDisplay ** display_ptr)
{
  GstContext *context;
  GstVulkanDisplay *display = NULL;

  gst_vulkan_global_context_query (element,
      GST_VULKAN_DISPLAY_CONTEXT_TYPE_STR);

  /* in case display_ptr does not alias the element's own field */
  context = gst_element_get_context (element,
      GST_VULKAN_DISPLAY_CONTEXT_TYPE_STR);
  if (context) {
    if (gst_context_get_vulkan_display (context, &display) && !*display_ptr)
      *display_ptr = g_steal_pointer (&display);
    gst_clear_object (&display);
    gst_context_unref (context);
  }
}

static void
_vk_instance_context_retrieve (GstElement * element,
    GstVulkanInstance ** instance_ptr)
{
  GstContext *context;
  GstVulkanInstance *instance = NULL;

  context = gst_element_get_context (element,
      GST_VULKAN_INSTANCE_CONTEXT_TYPE_STR);
  if (!context)
    return;

  if (gst_context_get_vulkan_instance (context, &instance) && !*instance_ptr)
    *instance_ptr = g_steal_pointer (&instance);

  gst_clear_object (&instance);
  gst_context_unref (context);
}

/*  4) Create a context by itself and post a GST_MESSAGE_HAVE_CONTEXT
 *     message.
 */
/*
 * @element: (transfer none):
 * @context: (transfer full):
 */
static void
_vk_context_propagate (GstElement * element, GstContext * context)
{
  GstMessage *msg;

  _init_context_debug ();

  gst_element_set_context (element, context);

  GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
      "posting have context (%" GST_PTR_FORMAT ") message", context);
  msg = gst_message_new_have_context (GST_OBJECT_CAST (element), context);
  gst_element_post_message (GST_ELEMENT_CAST (element), msg);
}

/**
 * gst_vulkan_ensure_element_data:
 * @element: a #GstElement
 * @display_ptr: (inout) (optional): the resulting #GstVulkanDisplay
 * @instance_ptr: (inout): the resulting #GstVulkanInstance
 *
 * Perform the steps necessary for retrieving a #GstVulkanInstance and
 * (optionally) an #GstVulkanDisplay from the surrounding elements or from
 * the application using the #GstContext mechanism.
 *
 * If the contents of @display_ptr or @instance_ptr are not %NULL, then no
 * #GstContext query is necessary and no #GstVulkanInstance or #GstVulkanDisplay
 * retrieval is performed.
 *
 * Returns: whether a #GstVulkanInstance exists in @instance_ptr and if
 *          @display_ptr is not %NULL, whether a #GstVulkanDisplay exists in
 *          @display_ptr
 *
 * Since: 1.18
 */
gboolean
gst_vulkan_ensure_element_data (GstElement * element,
    GstVulkanDisplay ** display_ptr, GstVulkanInstance ** instance_ptr)
{
  g_return_val_if_fail (element != NULL, FALSE);
  g_return_val_if_fail (instance_ptr != NULL, FALSE);

  /*  1) Check if the element already has a context of the specific
   *     type.
   */
  if (!*instance_ptr) {
    GError *error = NULL;
    GstContext *context = NULL;

    gst_vulkan_global_context_query (element,
        GST_VULKAN_INSTANCE_CONTEXT_TYPE_STR);

    _vk_instance_context_retrieve (element, instance_ptr);

    /* Neighbour or application set an instance context */
    if (!*instance_ptr) {

      /* If no neighboor, or application not interested, use system default */
      *instance_ptr = gst_vulkan_instance_new ();

      context = gst_context_new (GST_VULKAN_INSTANCE_CONTEXT_TYPE_STR, TRUE);
      gst_context_set_vulkan_instance (context, *instance_ptr);

      /* Collect instance extensions requested by neighbour elements (e.g. AMF),
       * enumerate instance capabilities, enable those names, then open. */
      {
        GstContext *merged_req = NULL;
        gchar **requested_instance_exts = NULL;
        gchar **p;

        gst_vulkan_requested_extensions_global_context_query (element,
            GST_VULKAN_REQUESTED_INSTANCE_EXTENSIONS_CONTEXT_TYPE_STR);
        merged_req =
            gst_vulkan_element_get_merged_requested_instance_extensions_context
            (element);
        if (merged_req) {
          requested_instance_exts =
              gst_vulkan_requested_extensions_context_dup_extensions
              (merged_req);
          gst_context_unref (merged_req);
        }
        if (requested_instance_exts) {
          if (!gst_vulkan_instance_fill_info (*instance_ptr, &error)) {
            GST_ELEMENT_ERROR (element, RESOURCE, NOT_FOUND,
                ("Failed to prepare vulkan instance"), ("%s", error->message));
            g_strfreev (requested_instance_exts);
            gst_clear_context (&context);
            gst_object_unref (*instance_ptr);
            *instance_ptr = NULL;
            g_clear_error (&error);
            return FALSE;
          }
          for (p = requested_instance_exts; *p; p++) {
            if (!gst_vulkan_instance_enable_extension (*instance_ptr, *p)) {
              GST_INFO_OBJECT (*instance_ptr,
                  "Could not enable requested instance extension %s", *p);
            }
          }
          g_strfreev (requested_instance_exts);
        }
      }
    }

    if (!gst_vulkan_instance_open (*instance_ptr, &error)) {
      GST_ELEMENT_ERROR (element, RESOURCE, NOT_FOUND,
          ("Failed to create vulkan instance"), ("%s", error->message));
      gst_clear_context (&context);
      gst_object_unref (*instance_ptr);
      *instance_ptr = NULL;
      g_clear_error (&error);
      return FALSE;
    }

    if (context)
      _vk_context_propagate (element, context);
  }

  /* we don't care about a display */
  if (!display_ptr)
    return *instance_ptr != NULL;

  if (!*display_ptr) {
    _vk_display_context_query (element, display_ptr);

    /* Neighbour found and it updated the display */
    if (!*display_ptr) {
      GstContext *context;

      /* instance is required before the display */
      g_return_val_if_fail (*instance_ptr != NULL, FALSE);

      /* If no neighboor, or application not interested, use system default */
      *display_ptr = gst_vulkan_display_new (*instance_ptr);

      context = gst_context_new (GST_VULKAN_DISPLAY_CONTEXT_TYPE_STR, TRUE);
      gst_context_set_vulkan_display (context, *display_ptr);

      _vk_context_propagate (element, context);
    }
  }

  return *display_ptr != NULL && *instance_ptr != NULL;
}

/**
 * gst_vulkan_ensure_element_device:
 * @element: a #GstElement
 * @instance: the #GstVulkanInstance
 * @device_ptr: (inout) (optional): the resulting #GstVulkanDevice
 * @device_id: The device number to use, 0 is default.
 *
 * Perform the steps necessary for retrieving a #GstVulkanDevice from
 * the surrounding elements or create a new device according to the device_id.
 *
 * If the contents of @device_ptr is not %NULL, then no
 * #GstContext query is necessary and no #GstVulkanDevice
 * retrieval is performed.
 *
 * Returns: whether a #GstVulkanDevice exists in @device_ptr
 *
 * Since: 1.26
 */
gboolean
gst_vulkan_ensure_element_device (GstElement * element,
    GstVulkanInstance * instance, GstVulkanDevice ** device_ptr,
    guint device_id)
{
  g_return_val_if_fail (instance != NULL, FALSE);

  if (!gst_vulkan_device_run_context_query (element, device_ptr)) {
    GError *error = NULL;

    GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
        "No device retrieved from peer elements");

    /* Allow an application to override device construction via the
     * GstVulkanInstance::create-device signal. If no handler claims it,
     * fall back to the default device construction. We cannot use
     * gst_vulkan_instance_create_device_with_index() here because that
     * also opens the device immediately, leaving no window to enable
     * neighbour-requested extensions. */
    g_signal_emit_by_name (instance, "create-device", device_id, device_ptr);
    if (!*device_ptr)
      *device_ptr = gst_vulkan_device_new_with_index (instance, device_id);

    if (!*device_ptr) {
      GST_ELEMENT_ERROR (element, RESOURCE, NOT_FOUND,
          ("Failed to create vulkan device"), (NULL));
      return FALSE;
    }

    /* Collect device extensions requested by neighbours; enable them on the
     * new device before gst_vulkan_device_open(). Pipeline-only negotiation
     * (no NEED_CONTEXT to the application). Application create-device handlers
     * should do the same if they substitute a device. */
    {
      GstQuery *query;
      GstContext *merged_req = NULL;
      gchar **requested_device_exts = NULL;
      gchar **p;

      query =
          gst_vulkan_requested_extensions_local_context_query (element,
          GST_VULKAN_REQUESTED_DEVICE_EXTENSIONS_CONTEXT_TYPE_STR, instance);
      if (query) {
        gst_query_parse_context (query, &merged_req);
        if (merged_req) {
          requested_device_exts =
              gst_vulkan_requested_extensions_context_dup_extensions
              (merged_req);
        }
        gst_query_unref (query);
      }
      if (requested_device_exts) {
        for (p = requested_device_exts; *p; p++) {
          if (!gst_vulkan_device_enable_extension (*device_ptr, *p)) {
            GST_INFO_OBJECT (*device_ptr,
                "Could not enable requested device extension %s", *p);
          }
        }
        g_strfreev (requested_device_exts);
      }
    }

    if (!gst_vulkan_device_open (*device_ptr, &error)) {
      GST_ELEMENT_ERROR (element, RESOURCE, NOT_FOUND,
          ("Failed to open vulkan device"),
          ("%s", error ? error->message : ""));
      g_clear_error (&error);
      gst_clear_object (device_ptr);
      return FALSE;
    }

    GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
        "Created a new device from %s",
        (*device_ptr)->physical_device->properties.deviceName);
  } else {
    if ((*device_ptr)->physical_device->device_index != device_id) {
      GST_CAT_INFO_OBJECT (GST_CAT_CONTEXT, element,
          "A device with a different id has been selected from a peer element");
    }
  }

  return *device_ptr != NULL;
}

/**
 * gst_vulkan_handle_set_context:
 * @element: a #GstElement
 * @context: a #GstContext
 * @display: (inout) (transfer full) (optional): location of a #GstVulkanDisplay
 * @instance: (inout) (transfer full): location of a #GstVulkanInstance
 *
 * Helper function for implementing #GstElementClass.set_context() in
 * Vulkan capable elements.
 *
 * Retrieve's the #GstVulkanDisplay or #GstVulkanInstance in @context and places
 * the result in @display or @instance respectively.
 *
 * Returns: whether the @display or @instance could be set successfully
 *
 * Since: 1.18
 */
gboolean
gst_vulkan_handle_set_context (GstElement * element, GstContext * context,
    GstVulkanDisplay ** display, GstVulkanInstance ** instance)
{
  GstVulkanDisplay *display_replacement = NULL;
  GstVulkanInstance *instance_replacement = NULL;
  const gchar *context_type;

  g_return_val_if_fail (instance != NULL, FALSE);

  if (!context)
    return FALSE;

  context_type = gst_context_get_context_type (context);

  if (display
      && g_strcmp0 (context_type, GST_VULKAN_DISPLAY_CONTEXT_TYPE_STR) == 0) {
    if (!gst_context_get_vulkan_display (context, &display_replacement)) {
      GST_WARNING_OBJECT (element, "Failed to get display from context");
      return FALSE;
    }
  } else if (g_strcmp0 (context_type,
          GST_VULKAN_INSTANCE_CONTEXT_TYPE_STR) == 0) {
    if (!gst_context_get_vulkan_instance (context, &instance_replacement)) {
      GST_WARNING_OBJECT (element, "Failed to get instance from context");
      return FALSE;
    }
  }

  if (display_replacement) {
    GstVulkanDisplay *old = *display;
    *display = display_replacement;

    if (old)
      gst_object_unref (old);
  }

  if (instance_replacement) {
    GstVulkanInstance *old = *instance;
    *instance = instance_replacement;

    if (old)
      gst_object_unref (old);
  }

  return TRUE;
}

/**
 * gst_vulkan_handle_context_query:
 * @element: a #GstElement
 * @query: a #GstQuery of type %GST_QUERY_CONTEXT
 * @display: (transfer none) (nullable): a #GstVulkanDisplay
 * @instance: (transfer none) (nullable): a #GstVulkanInstance
 * @device: (transfer none) (nullable): a #GstVulkanDevice
 *
 * Returns: Whether the @query was successfully responded to from the passed
 *          @display, @instance, and @device.
 *
 * Since: 1.18
 */
gboolean
gst_vulkan_handle_context_query (GstElement * element, GstQuery * query,
    GstVulkanDisplay * display, GstVulkanInstance * instance,
    GstVulkanDevice * device)
{
  if (gst_vulkan_display_handle_context_query (element, query, display))
    return TRUE;
  if (gst_vulkan_instance_handle_context_query (element, query, instance))
    return TRUE;
  if (gst_vulkan_device_handle_context_query (element, query, device))
    return TRUE;

  return FALSE;
}

static void
fill_vulkan_image_view_info (VkImage image, VkFormat format,
    VkImageViewCreateInfo * info)
{
  /* *INDENT-OFF* */
  *info = (VkImageViewCreateInfo) {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .pNext = NULL,
      .image = image,
      .format = format,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .flags = 0,
      .components = (VkComponentMapping) {
          VK_COMPONENT_SWIZZLE_R,
          VK_COMPONENT_SWIZZLE_G,
          VK_COMPONENT_SWIZZLE_B,
          VK_COMPONENT_SWIZZLE_A
      },
      .subresourceRange = (VkImageSubresourceRange) {
          .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
          .baseMipLevel = 0,
          .levelCount = 1,
          .baseArrayLayer = 0,
          .layerCount = 1,
      }
  };
  /* *INDENT-ON* */
}

static gboolean
find_compatible_view (GstVulkanImageView * view,
    const VkImageViewCreateInfo * info)
{
  return view->create_info.image == info->image
      && view->create_info.format == info->format
      && view->create_info.viewType == info->viewType
      && view->create_info.flags == info->flags
      && view->create_info.components.r == info->components.r
      && view->create_info.components.g == info->components.g
      && view->create_info.components.b == info->components.b
      && view->create_info.components.a == info->components.a
      && view->create_info.subresourceRange.aspectMask ==
      info->subresourceRange.aspectMask
      && view->create_info.subresourceRange.baseMipLevel ==
      info->subresourceRange.baseMipLevel
      && view->create_info.subresourceRange.levelCount ==
      info->subresourceRange.levelCount
      && view->create_info.subresourceRange.baseArrayLayer ==
      info->subresourceRange.baseArrayLayer
      && view->create_info.subresourceRange.layerCount ==
      info->subresourceRange.layerCount;
}

/**
 * gst_vulkan_get_or_create_image_view
 * @image: a #GstVulkanImageMemory
 *
 * Returns: (transfer full): a #GstVulkanImageView for @image matching the
 *                           original layout and format of @image
 *
 * Since: 1.18
 */
GstVulkanImageView *
gst_vulkan_get_or_create_image_view (GstVulkanImageMemory * image)
{
  return gst_vulkan_get_or_create_image_view_with_info (image, NULL);
}

/* Returns the part of the image usage that @format supports, e.g. without
 * VIDEO_DECODE_DST for a plane view of a decoded image, or without STORAGE for
 * an NV12 view of an EXTENDED_USAGE image. DRM modifier tiling keeps the whole
 * usage, as the format properties don't cover it. */
static VkImageUsageFlags
_get_view_usage (GstVulkanImageMemory * image, VkFormat format)
{
  GstVulkanFormatProperties props = { 0, };
  VkImageTiling tiling = image->create_info.tiling;

  if (tiling != VK_IMAGE_TILING_OPTIMAL && tiling != VK_IMAGE_TILING_LINEAR)
    return image->create_info.usage;

  gst_vulkan_physical_device_get_format_properties
      (image->device->physical_device, format, &props);

  return image->create_info.usage & gst_vulkan_format_features_to_usage
      (tiling == VK_IMAGE_TILING_LINEAR ?
      props.linear_tiling_feat : props.optimal_tiling_feat);
}

/* Only a view with a format other than the image's own, or extended usage
 * case, may not support the image usage */
static gboolean
_view_needs_usage_check (GstVulkanImageMemory * image, VkFormat format)
{
  return format != image->create_info.format
      || (image->create_info.flags & VK_IMAGE_CREATE_EXTENDED_USAGE_BIT);
}

/* VkImageViewUsageCreateInfo is core since Vulkan 1.1, or comes with
 * VK_KHR_maintenance2 */
static gboolean
_can_restrict_view_usage (GstVulkanDevice * device)
{
  if (gst_vulkan_physical_device_check_api_version (device->physical_device,
          1, 1, 0))
    return TRUE;

#if defined(VK_KHR_maintenance2)
  return gst_vulkan_device_is_extension_enabled (device,
      VK_KHR_MAINTENANCE_2_EXTENSION_NAME);
#else
  return FALSE;
#endif
}

/**
 * gst_vulkan_get_or_create_image_view_with_info
 * @image: a #GstVulkanImageMemory
 * @create_info: (nullable): a VkImageViewCreateInfo
 *
 * Create a new #GstVulkanImageView with a specific @create_info.
 *
 * A new view gets only the part of @image's usage its format supports,
 * unless @create_info already chains a VkImageViewUsageCreateInfo (requires
 * Vulkan 1.1 or VK_KHR_maintenance2). Existing views are reused regardless of
 * the pNext chain.
 *
 * Returns: (transfer full): a #GstVulkanImageView for @image matching the
 *                           original layout and format of @image
 *
 * Since: 1.24
 */
GstVulkanImageView *
gst_vulkan_get_or_create_image_view_with_info (GstVulkanImageMemory * image,
    const VkImageViewCreateInfo * create_info)
{
  VkImageViewCreateInfo _create_info;
  VkImageViewUsageCreateInfo usage_info;
  VkImageUsageFlags view_usage;
  GstVulkanImageView *ret;

  if (!create_info) {
    fill_vulkan_image_view_info (image->image, image->create_info.format,
        &_create_info);
    create_info = &_create_info;
  } else {
    g_return_val_if_fail (create_info->image == image->image, NULL);
    /* Differing format allowed only for a single-plane view (exactly one
     * VK_IMAGE_ASPECT_PLANE_n_BIT, nothing else) of a mutable-format
     * composite multi-plane image -- the one legitimate case this relaxes
     * for (see gst_vulkan_get_or_create_image_view_for_plane()). Any other
     * aspect mask combination still requires an exact format match. */
    g_return_val_if_fail (create_info->format == image->create_info.format
        || ((image->create_info.flags & VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT)
            && (create_info->subresourceRange.aspectMask ==
                VK_IMAGE_ASPECT_PLANE_0_BIT
                || create_info->subresourceRange.aspectMask ==
                VK_IMAGE_ASPECT_PLANE_1_BIT
                || create_info->subresourceRange.aspectMask ==
                VK_IMAGE_ASPECT_PLANE_2_BIT)), NULL);
  }

  ret = gst_vulkan_image_memory_find_view (image,
      (GstVulkanImageMemoryFindViewFunc) find_compatible_view,
      (gpointer) create_info);
  if (ret)
    return ret;

  if (_view_needs_usage_check (image, create_info->format)
      && !vk_find_struct (create_info->pNext,
          VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO)) {
    view_usage = _get_view_usage (image, create_info->format);

    if (view_usage == 0) {
      GST_WARNING_OBJECT (image->device, "Format %i supports none of the "
          "image usage 0x%x, not restricting the view usage",
          create_info->format, image->create_info.usage);
    } else if (view_usage != image->create_info.usage) {
      if (!_can_restrict_view_usage (image->device)) {
        GST_WARNING_OBJECT (image->device, "Restricting the view usage to "
            "0x%x requires Vulkan 1.1 or VK_KHR_maintenance2", view_usage);
      } else {
        /* *INDENT-OFF* */
        usage_info = (VkImageViewUsageCreateInfo) {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO,
            .pNext = create_info->pNext,
            .usage = view_usage,
        };
        /* *INDENT-ON* */
        if (create_info != &_create_info)
          _create_info = *create_info;
        _create_info.pNext = &usage_info;
        create_info = &_create_info;
      }
    }
  }

  ret = gst_vulkan_image_view_new (image, create_info);
  gst_vulkan_image_memory_add_view (image, ret);

  return ret;
}

/**
 * gst_vulkan_get_or_create_image_view_for_plane:
 * @buffer: a #GstBuffer holding Vulkan image memories
 * @info: the #GstVideoInfo describing @buffer's video format
 * @plane: the video plane index to get a view for
 * @error: (out) (optional): a #GError to fill on failure
 *
 * Like gst_vulkan_get_or_create_image_view(), but also handles @plane being
 * packed into a single composite #GstVulkanImageMemory (@buffer has one
 * memory), by deriving a single-plane view via the plane's own format and
 * VK_IMAGE_ASPECT_PLANE_0_BIT << @plane. That requires the image to be
 * created with VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT; if it is missing, @error is
 * set and %NULL is returned, as well as if the plane's format supports none
 * of the image usage. The view's usage is restricted as described in
 * gst_vulkan_get_or_create_image_view_with_info().
 *
 * Any other combination (more than one but fewer memories than planes) fails,
 * as do formats without planes (e.g. %GST_VIDEO_FORMAT_DMA_DRM).
 *
 * Returns: (transfer full) (nullable): a #GstVulkanImageView for @plane, or
 *          %NULL on failure
 *
 * Since: 1.30
 */
GstVulkanImageView *
gst_vulkan_get_or_create_image_view_for_plane (GstBuffer * buffer,
    const GstVideoInfo * info, guint plane, GError ** error)
{
  const GstVulkanFormatInfo *img_finfo;
  guint n_planes, n_mems;
  GstMemory *mem;
  GstVulkanImageMemory *img_mem;
  GstVulkanImageView *view;
  VkFormat plane_format;

  g_return_val_if_fail (GST_IS_BUFFER (buffer), NULL);
  g_return_val_if_fail (info != NULL, NULL);

  n_mems = gst_buffer_n_memory (buffer);
  n_planes = GST_VIDEO_INFO_N_PLANES (info);
  if (n_planes == 0) {
    g_set_error (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Per-plane views are not supported for opaque format %s",
        gst_video_format_to_string (GST_VIDEO_INFO_FORMAT (info)));
    return NULL;
  }
  g_return_val_if_fail (plane < n_planes, NULL);

  if (n_mems == n_planes) {
    mem = gst_buffer_peek_memory (buffer, plane);
    if (!gst_is_vulkan_image_memory (mem)) {
      g_set_error_literal (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
          "Buffer memory must be a GstVulkanImageMemory");
      return NULL;
    }
    view = gst_vulkan_get_or_create_image_view ((GstVulkanImageMemory *) mem);
    if (!view) {
      g_set_error_literal (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
          "Failed to create image view");
    }
    return view;
  }

  if (n_mems != 1) {
    g_set_error_literal (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Buffers with more than one but fewer memories than video planes "
        "are not supported");
    return NULL;
  }

  mem = gst_buffer_peek_memory (buffer, 0);
  if (!gst_is_vulkan_image_memory (mem)) {
    g_set_error_literal (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Buffer memory must be a GstVulkanImageMemory");
    return NULL;
  }
  img_mem = (GstVulkanImageMemory *) mem;

  img_finfo = gst_vulkan_format_get_info (img_mem->create_info.format);
  if (!img_finfo || !(img_finfo->aspect & (VK_IMAGE_ASPECT_PLANE_0_BIT <<
              plane))) {
    g_set_error (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Image of format %i has no plane %u", img_mem->create_info.format,
        plane);
    return NULL;
  }

  /* info is only read, the function just isn't const-correct */
  plane_format = gst_vulkan_format_from_video_info ((GstVideoInfo *) info,
      plane);
  if (plane_format == VK_FORMAT_UNDEFINED) {
    g_set_error (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "No Vulkan format for plane %u of %s", plane,
        gst_video_format_to_string (GST_VIDEO_INFO_FORMAT (info)));
    return NULL;
  }

  /* A view with a format other than the image's own requires a mutable-format
   * image, e.g. images allocated for video decoding by drivers that don't
   * allow it for the video profile. */
  if (plane_format != img_mem->create_info.format
      && !(img_mem->create_info.flags & VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT)) {
    g_set_error (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Cannot create a view for plane %u of a composite multi-plane image "
        "created without VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT", plane);
    return NULL;
  }

  /* gst_vulkan_get_or_create_image_view_with_info() restricts the view usage
   * to what the plane's format supports, but if none of the image usage is
   * supported, it only warns and creates an invalid view with the whole image
   * usage. Fail with an error instead. */
  if (_view_needs_usage_check (img_mem, plane_format)
      && _get_view_usage (img_mem, plane_format) == 0) {
    g_set_error (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Format %i of plane %u supports none of the image usage 0x%x",
        plane_format, plane, img_mem->create_info.usage);
    return NULL;
  }

  /* Create plane view with VK_IMAGE_ASPECT_PLANE_X_BIT */

  /* *INDENT-OFF* */
  VkImageViewCreateInfo view_info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .pNext = NULL,
      .image = img_mem->image,
      .format = plane_format,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .flags = 0,
      .components = (VkComponentMapping) {
          VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_G,
          VK_COMPONENT_SWIZZLE_B, VK_COMPONENT_SWIZZLE_A
      },
      .subresourceRange = (VkImageSubresourceRange) {
          .aspectMask = VK_IMAGE_ASPECT_PLANE_0_BIT << plane,
          .baseMipLevel = 0,
          .levelCount = 1,
          .baseArrayLayer = 0,
          .layerCount = 1,
      }
  };
  /* *INDENT-ON* */
  view = gst_vulkan_get_or_create_image_view_with_info (img_mem, &view_info);
  if (!view) {
    g_set_error_literal (error, GST_VULKAN_ERROR, GST_VULKAN_FAILED,
        "Failed to create image view with info");
  }
  return view;
}

#define SPIRV_MAGIC_NUMBER_NE 0x07230203
#define SPIRV_MAGIC_NUMBER_OE 0x03022307

/**
 * gst_vulkan_create_shader
 * @device: a #GstVulkanDevice
 * @code: the SPIR-V shader byte code
 * @size: length of @code.  Must be a multiple of 4
 * @error: (out) (optional): a #GError to fill on failure
 *
 * Returns: (transfer full): a #GstVulkanHandle for @image matching the
 *                           original layout and format of @image or %NULL
 *
 * Since: 1.18
 */
GstVulkanHandle *
gst_vulkan_create_shader (GstVulkanDevice * device, const gchar * code,
    gsize size, GError ** error)
{
  VkShaderModule shader;
  VkResult res;

  /* *INDENT-OFF* */
  VkShaderModuleCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .pNext = NULL,
      .flags = 0,
      .codeSize = size,
      .pCode = (const guint32 *) code
  };
  /* *INDENT-ON* */
  guint32 first_word;
  guint32 *new_code = NULL;

  g_return_val_if_fail (size >= 4, VK_NULL_HANDLE);
  g_return_val_if_fail (size % 4 == 0, VK_NULL_HANDLE);

  first_word = code[0] | code[1] << 8 | code[2] << 16 | code[3] << 24;
  g_return_val_if_fail (first_word == SPIRV_MAGIC_NUMBER_NE
      || first_word == SPIRV_MAGIC_NUMBER_OE, VK_NULL_HANDLE);
  if (first_word == SPIRV_MAGIC_NUMBER_OE) {
    /* endianness swap... */
    const guint32 *old_code = (const guint32 *) code;
    gsize i;

    GST_DEBUG ("performaing endianness conversion on spirv shader of size %"
        G_GSIZE_FORMAT, size);
    new_code = g_new0 (guint32, size / 4);

    for (i = 0; i < size / 4; i++) {
      guint32 old = old_code[i];
      guint32 new = 0;

      new |= (old & 0xff) << 24;
      new |= (old & 0xff00) << 8;
      new |= (old & 0xff0000) >> 8;
      new |= (old & 0xff000000) >> 24;
      new_code[i] = new;
    }

    first_word = ((guint32 *) new_code)[0];
    g_assert (first_word == SPIRV_MAGIC_NUMBER_NE);

    info.pCode = new_code;
  }

  res = vkCreateShaderModule (device->device, &info, NULL, &shader);
  g_free (new_code);
  if (gst_vulkan_error_to_g_error (res, error, "VkCreateShaderModule") < 0)
    return NULL;

  return gst_vulkan_handle_new_wrapped (device, GST_VULKAN_HANDLE_TYPE_SHADER,
      (GstVulkanHandleTypedef) shader, gst_vulkan_handle_free_shader, NULL);
}

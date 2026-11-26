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

#include <string.h>

#include "gstvkswapper.h"

/**
 * SECTION:vkswapper
 * @title: GstVulkanSwapper
 * @short_description: Vulkan helper object for rendering to a surface
 * @see_also: #GstVulkanWindow, #GstVulkanQueue
 *
 * #GstVulkanSwapper is a helper object for rendering to a surface exposed by
 * #GstVulkanWindow.
 */

#define GST_CAT_DEFAULT gst_vulkan_swapper_debug
GST_DEBUG_CATEGORY (GST_CAT_DEFAULT);

struct _GstVulkanSwapperPrivate
{
  VkSurfaceKHR surface;

  VkSurfaceCapabilitiesKHR surf_props;
  VkSurfaceFormatKHR *surf_formats;
  guint32 n_surf_formats;
  VkPresentModeKHR *surf_present_modes;
  guint32 n_surf_present_modes;

  VkSwapchainKHR swap_chain;
  GstVulkanImageMemory **swap_chain_images;
  guint32 n_swap_chain_images;
  GstVulkanHandle **present_semaphores;
  GPtrArray *swap_chain_fences;
  guint32 first_presented_image;
  GList *retired_swapchains;

  GstCaps *caps;
  GstVideoInfo v_info;

  PFN_vkGetPhysicalDeviceSurfaceSupportKHR GetPhysicalDeviceSurfaceSupportKHR;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR
      GetPhysicalDeviceSurfaceCapabilitiesKHR;
  PFN_vkGetPhysicalDeviceSurfaceFormatsKHR GetPhysicalDeviceSurfaceFormatsKHR;
    PFN_vkGetPhysicalDeviceSurfacePresentModesKHR
      GetPhysicalDeviceSurfacePresentModesKHR;
  PFN_vkCreateSwapchainKHR CreateSwapchainKHR;
  PFN_vkDestroySwapchainKHR DestroySwapchainKHR;
  PFN_vkGetSwapchainImagesKHR GetSwapchainImagesKHR;
  PFN_vkAcquireNextImageKHR AcquireNextImageKHR;
  PFN_vkQueuePresentKHR QueuePresentKHR;
  PFN_vkDestroySurfaceKHR DestroySurfaceKHR;

  /* <private> */
  /* runtime variables */
  gint to_quit;
  GstBuffer *current_buffer;
  gboolean any_current_extent;
  gboolean needs_swapchain_resize;

  /* signal handlers */
  gulong close_id;
  gulong draw_id;
  gulong resize_id;

  /* properties */
  gboolean force_aspect_ratio;
  gint par_n;
  gint par_d;

  GMutex render_lock;

  GstVulkanTrashList *trash_list;

  /* source sizes accounting for all aspect ratios */
  guint dar_width;
  guint dar_height;

  GstVideoRectangle surface_location;
  GstVideoRectangle display_rect;
};

enum
{
  PROP_0,
  PROP_FORCE_ASPECT_RATIO,
  PROP_PIXEL_ASPECT_RATIO,
};

#define DEFAULT_FORCE_ASPECT_RATIO TRUE
#define DEFAULT_PIXEL_ASPECT_RATIO_N 0
#define DEFAULT_PIXEL_ASPECT_RATIO_D 1

#define GET_PRIV(swapper) gst_vulkan_swapper_get_instance_private (swapper)

#define gst_vulkan_swapper_parent_class parent_class
G_DEFINE_TYPE_WITH_CODE (GstVulkanSwapper, gst_vulkan_swapper,
    GST_TYPE_OBJECT, G_ADD_PRIVATE (GstVulkanSwapper)
    GST_DEBUG_CATEGORY_INIT (GST_CAT_DEFAULT,
        "vulkanswapper", 0, "Vulkan Swapper"));

static void _on_window_draw (GstVulkanWindow * window, gpointer data);
static void _on_window_resize (GstVulkanWindow * window,
    guint width, guint height, gpointer data);
static void _clear_swap_chain_images (GstVulkanSwapper * swapper);

static inline GMutex *
render_get_lock (gpointer swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  return &priv->render_lock;
}

#define RENDER_LOCK(o) g_mutex_lock (render_get_lock(o));
#define RENDER_UNLOCK(o) g_mutex_unlock (render_get_lock(o));

static gboolean
_get_function_table (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstVulkanDevice *device = swapper->device;
  GstVulkanInstance *instance = gst_vulkan_device_get_instance (device);

  if (!instance) {
    GST_ERROR_OBJECT (swapper, "Failed to get instance from the device");
    return FALSE;
  }

  if (!gst_vulkan_device_is_extension_enabled (device,
          VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
    GST_ERROR_OBJECT (swapper, "Required extension \'%s\' is not enabled on "
        "device %" GST_PTR_FORMAT, VK_KHR_SWAPCHAIN_EXTENSION_NAME, device);
    return FALSE;
  }
#define GET_PROC_ADDRESS_REQUIRED(type, name) \
  G_STMT_START { \
    priv->G_PASTE (, name) = G_PASTE(G_PASTE(gst_vulkan_, type), _get_proc_address) (type, "vk" G_STRINGIFY(name)); \
    if (!priv->G_PASTE(, name)) { \
      GST_ERROR_OBJECT (swapper, "Failed to find required function vk" G_STRINGIFY(name)); \
      gst_object_unref (instance); \
      return FALSE; \
    } \
  } G_STMT_END

  GET_PROC_ADDRESS_REQUIRED (instance, GetPhysicalDeviceSurfaceSupportKHR);
  GET_PROC_ADDRESS_REQUIRED (instance, GetPhysicalDeviceSurfaceCapabilitiesKHR);
  GET_PROC_ADDRESS_REQUIRED (instance, GetPhysicalDeviceSurfaceFormatsKHR);
  GET_PROC_ADDRESS_REQUIRED (instance, GetPhysicalDeviceSurfacePresentModesKHR);
  GET_PROC_ADDRESS_REQUIRED (instance, DestroySurfaceKHR);
  GET_PROC_ADDRESS_REQUIRED (device, CreateSwapchainKHR);
  GET_PROC_ADDRESS_REQUIRED (device, DestroySwapchainKHR);
  GET_PROC_ADDRESS_REQUIRED (device, GetSwapchainImagesKHR);
  GET_PROC_ADDRESS_REQUIRED (device, AcquireNextImageKHR);
  GET_PROC_ADDRESS_REQUIRED (device, QueuePresentKHR);

  gst_object_unref (instance);

  return TRUE;

#undef GET_PROC_ADDRESS_REQUIRED
}

static VkColorSpaceKHR
_vk_color_space_from_vk_format (GstVulkanSwapper * swapper, VkFormat format)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  int i;

  for (i = 0; i < priv->n_surf_formats; i++) {
    if (format != priv->surf_formats[i].format)
      continue;
    return priv->surf_formats[i].colorSpace;
  }

  GST_WARNING_OBJECT (swapper, "unsupported format for swapper's colospaces");
  return VK_COLORSPACE_SRGB_NONLINEAR_KHR;
}

static void
_add_vk_format_to_list (GValue * list, VkFormat format)
{
  GstVideoFormat v_format;

  v_format = gst_vulkan_format_to_video_format (format);
  if (v_format) {
    const gchar *format_str = gst_video_format_to_string (v_format);
    GValue item = G_VALUE_INIT;
    GValue new_list = G_VALUE_INIT;

    g_value_init (&item, G_TYPE_STRING);
    g_value_set_string (&item, format_str);
    gst_value_list_merge (&new_list, list, &item);
    g_value_unset (&item);

    g_value_unset (list);
    *list = new_list;
  }
}

static gboolean
_vulkan_swapper_ensure_surface (GstVulkanSwapper * swapper, GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  if (!priv->surface) {
    if (!(priv->surface =
            gst_vulkan_window_get_surface (swapper->window, error))) {
      return FALSE;
    }
  }

  return TRUE;
}

struct choose_data
{
  GstVulkanSwapper *swapper;
  GstVulkanQueue *graphics_queue;
  GstVulkanQueue *present_queue;
};

static gboolean
_choose_queue (GstVulkanDevice * device, GstVulkanQueue * queue,
    struct choose_data *data)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (data->swapper);
  guint flags =
      device->physical_device->queue_family_props[queue->family].queueFlags;
  VkPhysicalDevice gpu;
  gboolean supports_present;

  gpu = gst_vulkan_device_get_physical_device (data->swapper->device);

  {
    VkResult err;
    GError *error = NULL;
    VkBool32 physical_device_supported;

    err =
        priv->GetPhysicalDeviceSurfaceSupportKHR (gpu,
        queue->index, priv->surface, &physical_device_supported);
    if (gst_vulkan_error_to_g_error (err, &error,
            "GetPhysicalDeviceSurfaceSupport") < 0) {
      GST_DEBUG_OBJECT (data->swapper,
          "surface not supported by the physical device: %s", error->message);
      g_clear_error (&error);
      return TRUE;
    }
  }

  supports_present =
      gst_vulkan_window_get_presentation_support (data->swapper->window,
      device, queue->index);

  if ((flags & VK_QUEUE_GRAPHICS_BIT) != 0) {
    if (supports_present) {
      /* found one that supports both */
      if (data->graphics_queue)
        gst_object_unref (data->graphics_queue);
      data->graphics_queue = gst_object_ref (queue);
      if (data->present_queue)
        gst_object_unref (data->present_queue);
      data->present_queue = gst_object_ref (queue);
      return FALSE;
    }
    if (!data->graphics_queue)
      data->present_queue = gst_object_ref (queue);
  } else if (supports_present) {
    if (!data->present_queue)
      data->present_queue = gst_object_ref (queue);
  }

  return TRUE;
}

/**
 * gst_vulkan_swapper_choose_queue:
 * @swapper: a #GstVulkanSwapper
 * @available_queue: (transfer none) (nullable): a #GstVulkanQueue chosen elsewhere
 * @error: a #GError
 */
gboolean
gst_vulkan_swapper_choose_queue (GstVulkanSwapper * swapper,
    GstVulkanQueue * available_queue, GError ** error)
{
  GstVulkanQueue *queue = NULL;

  if (!_vulkan_swapper_ensure_surface (swapper, error))
    return FALSE;

  if (swapper->exec)
    return TRUE;

  if (available_queue) {
    guint flags =
        swapper->device->physical_device->
        queue_family_props[available_queue->family].queueFlags;
    gboolean supports_present;

    supports_present =
        gst_vulkan_window_get_presentation_support (swapper->window,
        swapper->device, available_queue->index);
    if (supports_present && flags & VK_QUEUE_GRAPHICS_BIT)
      queue = gst_object_ref (available_queue);
  }

  if (!queue) {
    struct choose_data data;

    data.swapper = swapper;
    data.present_queue = NULL;
    data.graphics_queue = NULL;

    gst_vulkan_device_foreach_queue (swapper->device,
        (GstVulkanDeviceForEachQueueFunc) _choose_queue, &data);

    if (data.graphics_queue != data.present_queue) {
      /* FIXME: add support for separate graphics/present queues */
      g_set_error (error, GST_VULKAN_ERROR,
          VK_ERROR_INITIALIZATION_FAILED,
          "Failed to find a compatible present/graphics queue");
      if (data.present_queue)
        gst_object_unref (data.present_queue);
      if (data.graphics_queue)
        gst_object_unref (data.graphics_queue);
      return FALSE;
    }

    queue = gst_object_ref (data.present_queue);
    if (data.present_queue)
      gst_object_unref (data.present_queue);
    if (data.graphics_queue)
      gst_object_unref (data.graphics_queue);
  }

  GstVulkanCommandPool *cmd_pool;
  if (!(cmd_pool = gst_vulkan_queue_create_command_pool (queue, error))) {
    gst_clear_object (&queue);
    return FALSE;
  }
  gst_clear_object (&queue);

  swapper->exec = gst_vulkan_operation_new (cmd_pool);
  gst_clear_object (&cmd_pool);

  return TRUE;
}

static void
dump_surface_properties (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  GST_TRACE_OBJECT (swapper, "surface %"
      GST_VULKAN_NON_DISPATCHABLE_HANDLE_FORMAT ", n images [%"
      G_GUINT32_FORMAT ", %" G_GUINT32_FORMAT "], extent [%"
      GST_VULKAN_EXTENT2D_FORMAT ", %" GST_VULKAN_EXTENT2D_FORMAT
      "], max layers %" G_GUINT32_FORMAT " transforms supported 0x%x "
      "current transform 0x%x, alpha flags 0x%x, "
      "supported image usage flags 0x%x", priv->surface,
      priv->surf_props.minImageCount,
      priv->surf_props.maxImageCount,
      GST_VULKAN_EXTENT2D_ARGS (priv->surf_props.minImageExtent),
      GST_VULKAN_EXTENT2D_ARGS (priv->surf_props.maxImageExtent),
      priv->surf_props.maxImageArrayLayers,
      priv->surf_props.supportedTransforms,
      priv->surf_props.currentTransform,
      priv->surf_props.supportedCompositeAlpha,
      priv->surf_props.supportedUsageFlags);
}

static void
dump_surface_formats (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  int i;

  for (i = 0; i < priv->n_surf_formats; i++) {
    GST_DEBUG_OBJECT (swapper, "surface %"
        GST_VULKAN_NON_DISPATCHABLE_HANDLE_FORMAT
        " format 0x%x colorspace 0x%x", priv->surface,
        priv->surf_formats[i].format, priv->surf_formats[i].colorSpace);
  }
}

static void
dump_surface_present_modes (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  int i;

  for (i = 0; i < priv->n_surf_present_modes; i++) {
    GST_DEBUG_OBJECT (swapper, "surface %"
        GST_VULKAN_NON_DISPATCHABLE_HANDLE_FORMAT " present modes 0x%x",
        priv->surface, priv->surf_present_modes[i]);
  }
}

static gboolean
_vulkan_swapper_retrieve_surface_properties (GstVulkanSwapper * swapper,
    GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  VkPhysicalDevice gpu;
  VkResult err;

  if (priv->surf_formats)
    return TRUE;

  gpu = gst_vulkan_device_get_physical_device (swapper->device);

  if (!gst_vulkan_swapper_choose_queue (swapper, NULL, error))
    return FALSE;

  err =
      priv->GetPhysicalDeviceSurfaceCapabilitiesKHR (gpu,
      priv->surface, &priv->surf_props);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfaceCapabilitiesKHR") < 0)
    return FALSE;

  dump_surface_properties (swapper);

  err =
      priv->GetPhysicalDeviceSurfaceFormatsKHR (gpu,
      priv->surface, &priv->n_surf_formats, NULL);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfaceFormatsKHR") < 0)
    return FALSE;

  priv->surf_formats = g_new0 (VkSurfaceFormatKHR, priv->n_surf_formats);
  err =
      priv->GetPhysicalDeviceSurfaceFormatsKHR (gpu,
      priv->surface, &priv->n_surf_formats, priv->surf_formats);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfaceFormatsKHR") < 0)
    return FALSE;

  dump_surface_formats (swapper);

  err =
      priv->GetPhysicalDeviceSurfacePresentModesKHR (gpu,
      priv->surface, &priv->n_surf_present_modes, NULL);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfacePresentModesKHR") < 0)
    return FALSE;

  priv->surf_present_modes =
      g_new0 (VkPresentModeKHR, priv->n_surf_present_modes);
  err =
      priv->GetPhysicalDeviceSurfacePresentModesKHR (gpu,
      priv->surface, &priv->n_surf_present_modes, priv->surf_present_modes);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfacePresentModesKHR") < 0)
    return FALSE;

  dump_surface_present_modes (swapper);

  return TRUE;
}

static gboolean
_on_window_close (GstVulkanWindow * window, gpointer data)
{
  GstVulkanSwapper *swapper = g_weak_ref_get ((GWeakRef *) data);
  GstVulkanSwapperPrivate *priv;

  if (!swapper)
    return TRUE;

  priv = GET_PRIV (swapper);

  g_atomic_int_set (&priv->to_quit, 1);
  g_object_unref (swapper);

  return TRUE;
}

static void
gst_vulkan_swapper_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  GstVulkanSwapper *swapper = GST_VULKAN_SWAPPER (object);
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  switch (prop_id) {
    case PROP_FORCE_ASPECT_RATIO:
      RENDER_LOCK (swapper);
      priv->force_aspect_ratio = g_value_get_boolean (value);
      RENDER_UNLOCK (swapper);
      break;
    case PROP_PIXEL_ASPECT_RATIO:
      RENDER_LOCK (swapper);
      priv->par_n = gst_value_get_fraction_numerator (value);
      priv->par_d = gst_value_get_fraction_denominator (value);
      RENDER_UNLOCK (swapper);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_vulkan_swapper_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec)
{
  GstVulkanSwapper *swapper = GST_VULKAN_SWAPPER (object);
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  switch (prop_id) {
    case PROP_FORCE_ASPECT_RATIO:
      RENDER_LOCK (swapper);
      g_value_set_boolean (value, priv->force_aspect_ratio);
      RENDER_UNLOCK (swapper);
      break;
    case PROP_PIXEL_ASPECT_RATIO:
      RENDER_LOCK (swapper);
      gst_value_set_fraction (value, priv->par_n, priv->par_d);
      RENDER_UNLOCK (swapper);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

/* A retired swapchain must outlive both its GPU work and presentation. */
struct _SwapchainDestroyData
{
  PFN_vkDestroySwapchainKHR DestroySwapchainKHR;
  VkSwapchainKHR swapchain;
  GstVulkanImageMemory **images;
  GstVulkanHandle **present_semaphores;
  guint32 n_images;
  GPtrArray *fences;
  GstVulkanFence *present_fence;
  gboolean presented;
};

static void
_trash_notify_destroy_swapchain (GstVulkanDevice * device, gpointer user_data)
{
  struct _SwapchainDestroyData *data = user_data;

  for (guint i = 0; i < data->n_images; i++) {
    if (data->images && data->images[i])
      gst_memory_unref ((GstMemory *) data->images[i]);
    if (data->present_semaphores)
      gst_clear_vulkan_handle (&data->present_semaphores[i]);
  }
  g_free (data->images);
  g_free (data->present_semaphores);
  g_ptr_array_unref (data->fences);
  if (data->present_fence)
    gst_vulkan_fence_unref (data->present_fence);
  GST_TRACE_OBJECT (device, "Destroying old swapchain %"
      GST_VULKAN_NON_DISPATCHABLE_HANDLE_FORMAT, data->swapchain);
  data->DestroySwapchainKHR (device->device, data->swapchain, NULL);
  g_free (data);
}

static void
_retire_swapchain (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  struct _SwapchainDestroyData *data;

  if (priv->swap_chain == VK_NULL_HANDLE)
    return;

  data = g_new0 (struct _SwapchainDestroyData, 1);
  data->DestroySwapchainKHR = priv->DestroySwapchainKHR;
  data->swapchain = priv->swap_chain;
  data->images = priv->swap_chain_images;
  data->present_semaphores = priv->present_semaphores;
  data->n_images = priv->n_swap_chain_images;
  data->fences = priv->swap_chain_fences;
  data->presented = priv->first_presented_image != G_MAXUINT32;
  priv->retired_swapchains = g_list_prepend (priv->retired_swapchains, data);

  priv->swap_chain = VK_NULL_HANDLE;
  priv->swap_chain_images = NULL;
  priv->present_semaphores = NULL;
  priv->n_swap_chain_images = 0;
  priv->swap_chain_fences =
      g_ptr_array_new_with_free_func ((GDestroyNotify) gst_vulkan_fence_unref);
  priv->first_presented_image = G_MAXUINT32;
}

static void
_remove_signaled_fences (GPtrArray * fences)
{
  for (guint i = 0; i < fences->len;) {
    if (gst_vulkan_fence_is_signaled (g_ptr_array_index (fences, i)))
      g_ptr_array_remove_index_fast (fences, i);
    else
      i++;
  }
}

static void
_gc_retired_swapchains (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GList *l = priv->retired_swapchains;

  _remove_signaled_fences (priv->swap_chain_fences);
  while (l) {
    struct _SwapchainDestroyData *data = l->data;
    GList *next = l->next;
    gboolean destroy = FALSE;

    _remove_signaled_fences (data->fences);
    if (!data->fences->len) {
      if (data->present_fence) {
        gst_vulkan_trash_list_add (priv->trash_list,
            gst_vulkan_trash_list_acquire (priv->trash_list,
                data->present_fence, _trash_notify_destroy_swapchain, data));
        destroy = TRUE;
      } else if (!data->presented) {
        /* No image was ever presented from this swapchain, so there is no
         * presentation engine reference to wait for. */
        _trash_notify_destroy_swapchain (swapper->device, data);
        destroy = TRUE;
      }
    }
    if (destroy)
      priv->retired_swapchains =
          g_list_delete_link (priv->retired_swapchains, l);
    l = next;
  }
  gst_vulkan_trash_list_gc (priv->trash_list);
}

/* Reacquiring the first presented image proves that presentation has finished
 * once the acquisition fence signals. This also retires presentations from
 * older swapchains, including chains replaced without presenting an image.
 * See the Vulkan swapchain_recreation sample. */
static void
_swapchain_image_acquired (GstVulkanSwapper * swapper, guint32 index,
    GstVulkanFence * fence)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  if (index == priv->first_presented_image) {
    for (GList * l = priv->retired_swapchains; l; l = l->next) {
      struct _SwapchainDestroyData *data = l->data;
      if (!data->present_fence)
        data->present_fence = gst_vulkan_fence_ref (fence);
    }
  }

  /* A rendering fence does not cover the presentation engine's semaphore
   * wait. Only release the previous present semaphore after reacquisition. */
  if (priv->present_semaphores[index]) {
    gst_vulkan_trash_list_add (priv->trash_list,
        gst_vulkan_trash_list_acquire (priv->trash_list, fence,
            gst_vulkan_trash_mini_object_unref,
            (GstMiniObject *) priv->present_semaphores[index]));
    priv->present_semaphores[index] = NULL;
  }
}

static void
gst_vulkan_swapper_finalize (GObject * object)
{
  GstVulkanSwapper *swapper = GST_VULKAN_SWAPPER (object);
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstVulkanInstance *instance =
      gst_vulkan_device_get_instance (swapper->device);

  if (priv->draw_id)
    g_signal_handler_disconnect (swapper->window, priv->draw_id);
  priv->draw_id = 0;

  if (priv->close_id)
    g_signal_handler_disconnect (swapper->window, priv->close_id);
  priv->close_id = 0;

  if (priv->resize_id)
    g_signal_handler_disconnect (swapper->window, priv->resize_id);
  priv->resize_id = 0;

  /* There will be no more acquisitions to prove presentation completion.
   * Drain the queue at teardown, including MoltenVK's Metal command buffers. */
  if (swapper->exec) {
    GstVulkanCommandPool *cmd_pool =
        gst_vulkan_operation_get_command_pool (swapper->exec);
    gst_vulkan_queue_submit_lock (cmd_pool->queue);
    vkQueueWaitIdle (cmd_pool->queue->queue);
    gst_vulkan_queue_submit_unlock (cmd_pool->queue);
    gst_vulkan_operation_wait (swapper->exec);
  }

  if (!gst_vulkan_trash_list_wait (priv->trash_list, -1))
    GST_WARNING_OBJECT (swapper, "Failed to wait for all fences to complete "
        "before shutting down");
  gst_object_unref (priv->trash_list);
  priv->trash_list = NULL;

  _clear_swap_chain_images (swapper);
  _retire_swapchain (swapper);

  for (GList * l = priv->retired_swapchains; l; l = l->next) {
    struct _SwapchainDestroyData *data = l->data;

    /* Acquisitions are not queue submissions, so wait for them explicitly. */
    for (guint i = 0; i < data->fences->len; i++) {
      GstVulkanFence *fence = g_ptr_array_index (data->fences, i);
      if (!gst_vulkan_fence_is_signaled (fence))
        vkWaitForFences (swapper->device->device, 1,
            &fence->fence, VK_TRUE, G_MAXUINT64);
    }
    _trash_notify_destroy_swapchain (swapper->device, data);
  }
  g_list_free (priv->retired_swapchains);
  g_ptr_array_unref (priv->swap_chain_fences);

  if (priv->surface) {
    priv->DestroySurfaceKHR (instance->instance, priv->surface, NULL);
  }
  priv->surface = VK_NULL_HANDLE;

  g_free (priv->surf_present_modes);
  priv->surf_present_modes = NULL;

  g_free (priv->surf_formats);
  priv->surf_formats = NULL;

  gst_buffer_replace (&priv->current_buffer, NULL);
  gst_caps_replace (&priv->caps, NULL);

  g_mutex_clear (&priv->render_lock);

  gst_clear_object (&swapper->exec);

  if (swapper->device)
    gst_object_unref (swapper->device);
  swapper->device = NULL;

  if (swapper->window)
    gst_object_unref (swapper->window);
  swapper->window = NULL;

  gst_object_unref (instance);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_vulkan_swapper_init (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);

  g_mutex_init (&priv->render_lock);

  priv->force_aspect_ratio = DEFAULT_FORCE_ASPECT_RATIO;
  priv->par_n = DEFAULT_PIXEL_ASPECT_RATIO_N;
  priv->par_d = DEFAULT_PIXEL_ASPECT_RATIO_D;

  priv->trash_list = gst_vulkan_trash_fence_list_new ();
  priv->swap_chain_fences =
      g_ptr_array_new_with_free_func ((GDestroyNotify) gst_vulkan_fence_unref);
  priv->first_presented_image = G_MAXUINT32;
}

static void
gst_vulkan_swapper_class_init (GstVulkanSwapperClass * klass)
{
  GObjectClass *gobject_class = (GObjectClass *) klass;

  gobject_class->set_property = gst_vulkan_swapper_set_property;
  gobject_class->get_property = gst_vulkan_swapper_get_property;
  gobject_class->finalize = gst_vulkan_swapper_finalize;

  g_object_class_install_property (gobject_class, PROP_FORCE_ASPECT_RATIO,
      g_param_spec_boolean ("force-aspect-ratio", "Force aspect ratio",
          "When enabled, scaling will respect original aspect ratio",
          DEFAULT_FORCE_ASPECT_RATIO,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

  g_object_class_install_property (gobject_class, PROP_PIXEL_ASPECT_RATIO,
      gst_param_spec_fraction ("pixel-aspect-ratio", "Pixel Aspect Ratio",
          "The pixel aspect ratio of the device", 0, 1, G_MAXINT, 1, 1, 1,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));
}

static gpointer
_new_window_callback_target (GstVulkanSwapper * swapper)
{
  GWeakRef *ref = g_new0 (GWeakRef, 1);

  g_weak_ref_init (ref, swapper);
  return ref;
}

static void
_free_window_callback_target (gpointer data, GClosure * closure)
{
  GWeakRef *ref = data;

  g_weak_ref_clear (ref);
  g_free (ref);
}

GstVulkanSwapper *
gst_vulkan_swapper_new (GstVulkanDevice * device, GstVulkanWindow * window)
{
  GstVulkanSwapper *swapper;
  GstVulkanSwapperPrivate *priv;

  swapper = g_object_new (GST_TYPE_VULKAN_SWAPPER, NULL);
  gst_object_ref_sink (swapper);
  swapper->device = gst_object_ref (device);
  swapper->window = gst_object_ref (window);

  if (!_get_function_table (swapper)) {
    gst_object_unref (swapper);
    return NULL;
  }
  priv = GET_PRIV (swapper);

  priv->close_id = g_signal_connect_data (swapper->window, "close",
      (GCallback) _on_window_close, _new_window_callback_target (swapper),
      _free_window_callback_target, 0);
  priv->draw_id = g_signal_connect_data (swapper->window, "draw",
      (GCallback) _on_window_draw, _new_window_callback_target (swapper),
      _free_window_callback_target, 0);
  priv->resize_id = g_signal_connect_data (swapper->window, "resize",
      (GCallback) _on_window_resize,
      _new_window_callback_target (swapper), _free_window_callback_target, 0);

  return swapper;
}

GstCaps *
gst_vulkan_swapper_get_supported_caps (GstVulkanSwapper * swapper,
    GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstStructure *s;
  GstCaps *caps, *allowed_caps, *intersect;

  g_return_val_if_fail (GST_IS_VULKAN_SWAPPER (swapper), NULL);

  RENDER_LOCK (swapper);
  if (!_vulkan_swapper_retrieve_surface_properties (swapper, error)) {
    RENDER_UNLOCK (swapper);
    return NULL;
  }

  caps = gst_caps_new_empty_simple ("video/x-raw");
  gst_caps_set_features (caps, 0,
      gst_caps_features_new_single_static_str
      (GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE));
  s = gst_caps_get_structure (caps, 0);

  {
    int i;
    GValue list = G_VALUE_INIT;

    g_value_init (&list, GST_TYPE_LIST);

    if (priv->n_surf_formats
        && priv->surf_formats[0].format == VK_FORMAT_UNDEFINED) {
      _add_vk_format_to_list (&list, VK_FORMAT_B8G8R8A8_UNORM);
    } else {
      for (i = 0; i < priv->n_surf_formats; i++) {
        _add_vk_format_to_list (&list, priv->surf_formats[i].format);
      }
    }

    gst_structure_set_value (s, "format", &list);
    g_value_unset (&list);
  }
  RENDER_UNLOCK (swapper);

  {
    guint32 max_dim =
        swapper->device->physical_device->properties.limits.maxImageDimension2D;

    gst_structure_set (s, "width", GST_TYPE_INT_RANGE, 1, (gint) max_dim,
        "height", GST_TYPE_INT_RANGE, 1, (gint) max_dim, "pixel-aspect-ratio",
        GST_TYPE_FRACTION, 1, 1, "framerate", GST_TYPE_FRACTION_RANGE, 0, 1,
        G_MAXINT, 1, NULL);
  }

  /* Make sure we only advertise what's listed in GST_VULKAN_SWAPPER_VIDEO_FORMATS */
  allowed_caps =
      gst_caps_from_string (GST_VIDEO_CAPS_MAKE_WITH_FEATURES
      (GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE, GST_VULKAN_SWAPPER_VIDEO_FORMATS));

  intersect =
      gst_caps_intersect_full (caps, allowed_caps, GST_CAPS_INTERSECT_FIRST);

  gst_caps_unref (allowed_caps);
  gst_caps_unref (caps);

  GST_INFO_OBJECT (swapper, "Probed the following caps %" GST_PTR_FORMAT,
      intersect);

  return intersect;
}

static void
_clear_swap_chain_images (GstVulkanSwapper * swapper)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  guint32 i;

  for (i = 0; priv->swap_chain_images && i < priv->n_swap_chain_images; i++) {
    if (priv->swap_chain_images[i])
      gst_memory_unref ((GstMemory *) priv->swap_chain_images[i]);
  }

  g_clear_pointer (&priv->swap_chain_images, g_free);
  priv->n_swap_chain_images = 0;
}

static gboolean
_allocate_swapchain (GstVulkanSwapper * swapper, GstCaps * caps,
    VkSwapchainKHR old_swap_chain, GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  VkSurfaceTransformFlagsKHR preTransform;
  VkCompositeAlphaFlagsKHR alpha_flags;
  VkPresentModeKHR present_mode;
  VkImageUsageFlags usage = 0;
  VkColorSpaceKHR color_space;
  VkImage *swap_chain_images = NULL;
  VkSwapchainKHR new_swap_chain = VK_NULL_HANDLE;
  GstVulkanImageMemory **images = NULL;
  GstVulkanBarrierState *barriers;
  GstVulkanHandle **semaphores = NULL;
  VkExtent2D swapchain_dims;
  guint32 n_images_wanted;
  VkPhysicalDevice gpu;
  VkFormat format;
  VkResult err;
  guint32 i;

  if (!_vulkan_swapper_ensure_surface (swapper, error))
    return FALSE;

  gpu = gst_vulkan_device_get_physical_device (swapper->device);
  err =
      priv->GetPhysicalDeviceSurfaceCapabilitiesKHR (gpu,
      priv->surface, &priv->surf_props);
  if (gst_vulkan_error_to_g_error (err, error,
          "GetPhysicalDeviceSurfaceCapabilitiesKHR") < 0)
    return FALSE;

  /* width and height are either both -1, or both not -1. */
  if (priv->surf_props.currentExtent.width == -1) {
    /* If the surface size is undefined, the size is set to
     * the size of the images requested. */
    guint width, height;
    gst_vulkan_window_get_surface_dimensions (swapper->window, &width, &height);
    swapchain_dims.width = width;
    swapchain_dims.height = height;
    priv->any_current_extent = TRUE;
    GST_DEBUG_OBJECT (swapper, "using requested swapchain dimensions %ux%u "
        "from window", width, height);
  } else {
    /* If the surface size is defined, the swap chain size must match */
    swapchain_dims = priv->surf_props.currentExtent;
    priv->any_current_extent = FALSE;
    GST_DEBUG_OBJECT (swapper, "using current swapchain dimensions %ux%u",
        priv->surf_props.currentExtent.width,
        priv->surf_props.currentExtent.height);
  }
  priv->surface_location.w = swapchain_dims.width;
  priv->surface_location.h = swapchain_dims.height;

  /* If mailbox mode is available, use it, as is the lowest-latency non-
   * tearing mode.  If not, try IMMEDIATE which will usually be available,
   * and is fastest (though it tears).  If not, fall back to FIFO which is
   * always available. */
  present_mode = VK_PRESENT_MODE_FIFO_KHR;
  for (i = 0; i < priv->n_surf_present_modes; i++) {
    GST_TRACE_OBJECT (swapper,
        "surface %" GST_VULKAN_NON_DISPATCHABLE_HANDLE_FORMAT
        " has present mode \'%s\' (0x%x)", priv->surface,
        gst_vulkan_present_mode_to_string (priv->surf_present_modes[i]),
        priv->surf_present_modes[i]);

    if (priv->surf_present_modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
      present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
      break;
    }
    if ((present_mode != VK_PRESENT_MODE_MAILBOX_KHR) &&
        (priv->surf_present_modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR)) {
      present_mode = VK_PRESENT_MODE_IMMEDIATE_KHR;
    }
  }
  GST_DEBUG_OBJECT (swapper, "using present mode \'%s\'",
      gst_vulkan_present_mode_to_string (present_mode));

  /* Determine the number of VkImage's to use in the swap chain (we desire to
   * own only 1 image at a time, besides the images being displayed and
   * queued for display): */
  n_images_wanted = priv->surf_props.minImageCount + 1;
  if ((priv->surf_props.maxImageCount > 0) &&
      (n_images_wanted > priv->surf_props.maxImageCount)) {
    /* Application must settle for fewer images than desired: */
    n_images_wanted = priv->surf_props.maxImageCount;
  }

  if (priv->surf_props.
      supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) {
    preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
  } else {
    preTransform = priv->surf_props.currentTransform;
  }

  format = gst_vulkan_format_from_video_info (&priv->v_info, 0);
  color_space = _vk_color_space_from_vk_format (swapper, format);

  if ((priv->surf_props.supportedCompositeAlpha &
          VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0) {
    alpha_flags = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  } else if ((priv->surf_props.supportedCompositeAlpha &
          VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR) != 0) {
    alpha_flags = VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR;
  } else if ((priv->surf_props.supportedCompositeAlpha &
          VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR) != 0) {
    alpha_flags = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  } else {
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED,
        "Incorrect alpha flags (0x%x) available for the swap images",
        priv->surf_props.supportedCompositeAlpha);
    return FALSE;
  }

  if ((priv->surf_props.supportedUsageFlags &
          VK_IMAGE_USAGE_TRANSFER_DST_BIT) != 0) {
    usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  } else {
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED,
        "Incorrect usage flags (0x%x) available for the swap images",
        priv->surf_props.supportedUsageFlags);
    return FALSE;
  }
  if ((priv->
          surf_props.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)
      != 0) {
    usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  } else {
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED,
        "Incorrect usage flags (0x%x) available for the swap images",
        priv->surf_props.supportedUsageFlags);
    return FALSE;
  }

  {
    VkSwapchainCreateInfoKHR swap_chain_info = { 0, };

    /* *INDENT-OFF* */
    swap_chain_info = (VkSwapchainCreateInfoKHR) {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext = NULL,
        .surface = priv->surface,
        .minImageCount = n_images_wanted,
        .imageFormat = format,
        .imageColorSpace = color_space,
        .imageExtent = swapchain_dims,
        .imageArrayLayers = 1,
        .imageUsage = usage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = NULL,
        .preTransform = preTransform,
        .presentMode = present_mode,
        .compositeAlpha = alpha_flags,
        .clipped = TRUE,
        .oldSwapchain = old_swap_chain
    };
    /* *INDENT-ON* */

    err =
        priv->CreateSwapchainKHR (swapper->device->device,
        &swap_chain_info, NULL, &new_swap_chain);
    if (gst_vulkan_error_to_g_error (err, error, "vkCreateSwapchainKHR") < 0)
      return FALSE;

    /* _swapchain_resize retains the old swapchain until presentation and
     * all outstanding acquisitions and rendering have completed. */
  }

  err =
      priv->GetSwapchainImagesKHR (swapper->device->device,
      new_swap_chain, &priv->n_swap_chain_images, NULL);
  if (gst_vulkan_error_to_g_error (err, error, "vkGetSwapchainImagesKHR") < 0)
    goto fail;

  swap_chain_images = g_new0 (VkImage, priv->n_swap_chain_images);
  err =
      priv->GetSwapchainImagesKHR (swapper->device->device,
      new_swap_chain, &priv->n_swap_chain_images, swap_chain_images);
  if (gst_vulkan_error_to_g_error (err, error, "vkGetSwapchainImagesKHR") < 0)
    goto fail;

  semaphores = g_new0 (GstVulkanHandle *, priv->n_swap_chain_images);
  images = g_new0 (GstVulkanImageMemory *, priv->n_swap_chain_images);
  barriers = gst_vulkan_operation_get_barriers (swapper->exec);
  for (i = 0; i < priv->n_swap_chain_images; i++) {
    images[i] = (GstVulkanImageMemory *)
        gst_vulkan_image_memory_wrapped (swapper->device, swap_chain_images[i],
        format, swapchain_dims.width, swapchain_dims.height,
        VK_IMAGE_TILING_OPTIMAL, usage, NULL, NULL);
    if (!images[i]) {
      g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_OUT_OF_HOST_MEMORY,
          "Failed to wrap swapchain image %u", i);
      goto fail;
    }

    gst_vulkan_barrier_state_update_image_barrier (barriers, images[i],
        VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
        VK_IMAGE_LAYOUT_UNDEFINED, NULL);
  }

  g_free (swap_chain_images);

  priv->swap_chain = new_swap_chain;
  priv->swap_chain_images = images;
  priv->present_semaphores = semaphores;

  return TRUE;

fail:
  if (new_swap_chain != VK_NULL_HANDLE)
    priv->DestroySwapchainKHR (swapper->device->device, new_swap_chain, NULL);
  for (i = 0; images && i < priv->n_swap_chain_images; i++) {
    if (images[i])
      gst_memory_unref ((GstMemory *) images[i]);
  }
  g_free (images);
  g_free (semaphores);
  g_free (swap_chain_images);
  priv->n_swap_chain_images = 0;
  return FALSE;
}

static gboolean
_swapchain_resize (GstVulkanSwapper * swapper, GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  VkSwapchainKHR old_swap_chain;

  if (!swapper->exec) {
    if (!_vulkan_swapper_retrieve_surface_properties (swapper, error))
      return FALSE;
  }

  _clear_swap_chain_images (swapper);

  /* Keep retired chains until the first presentation of a replacement has
   * completed. Repeated resizes carry this responsibility forward. */
  old_swap_chain = priv->swap_chain;
  _retire_swapchain (swapper);

  if (!_allocate_swapchain (swapper, priv->caps, old_swap_chain, error))
    return FALSE;

  /* Free swapchains that were retired without ever presenting. */
  _gc_retired_swapchains (swapper);

  return TRUE;
}


static gboolean
configure_display_from_info (GstVulkanSwapper * swapper, GstVideoInfo * vinfo,
    guint * dar_width, guint * dar_height)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  gint width;
  gint height;
  gboolean ok;
  gint par_n, par_d;
  gint display_par_n, display_par_d;
  guint display_ratio_num, display_ratio_den;

  width = GST_VIDEO_INFO_WIDTH (vinfo);
  height = GST_VIDEO_INFO_HEIGHT (vinfo);

  par_n = GST_VIDEO_INFO_PAR_N (vinfo);
  par_d = GST_VIDEO_INFO_PAR_D (vinfo);

  if (!par_n)
    par_n = 1;

  /* get display's PAR */
  if (priv->par_n != 0 && priv->par_d != 0) {
    display_par_n = priv->par_n;
    display_par_d = priv->par_d;
  } else {
    display_par_n = 1;
    display_par_d = 1;
  }

  ok = gst_video_calculate_display_ratio (&display_ratio_num,
      &display_ratio_den, width, height, par_n, par_d, display_par_n,
      display_par_d);

  if (!ok)
    return FALSE;

  GST_TRACE_OBJECT (swapper, "PAR: %u/%u DAR:%u/%u", par_n, par_d,
      display_par_n, display_par_d);

  if (height % display_ratio_den == 0) {
    GST_DEBUG_OBJECT (swapper, "keeping video height");
    *dar_width = (guint)
        gst_util_uint64_scale_int (height, display_ratio_num,
        display_ratio_den);
    *dar_height = height;
  } else if (width % display_ratio_num == 0) {
    GST_DEBUG_OBJECT (swapper, "keeping video width");
    *dar_width = width;
    *dar_height = (guint)
        gst_util_uint64_scale_int (width, display_ratio_den, display_ratio_num);
  } else {
    GST_DEBUG_OBJECT (swapper, "approximating while keeping video height");
    *dar_width = (guint)
        gst_util_uint64_scale_int (height, display_ratio_num,
        display_ratio_den);
    *dar_height = height;
  }
  GST_DEBUG_OBJECT (swapper, "scaling to %dx%d", *dar_width, *dar_height);

  return TRUE;
}

gboolean
gst_vulkan_swapper_set_caps (GstVulkanSwapper * swapper, GstCaps * caps,
    GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstVideoInfo v_info;
  guint dar_width, dar_height;

  if (!gst_video_info_from_caps (&v_info, caps)) {
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED, "Failed to get GstVideoInfo from caps");
    return FALSE;
  }

  RENDER_LOCK (swapper);

  if (!configure_display_from_info (swapper, &v_info, &dar_width, &dar_height)) {
    RENDER_UNLOCK (swapper);
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED, "Failed to configure display sizes");
    return FALSE;
  }

  priv->v_info = v_info;
  priv->dar_width = dar_width;
  priv->dar_height = dar_height;
  gst_caps_replace (&priv->caps, caps);

  priv->needs_swapchain_resize = TRUE;

  RENDER_UNLOCK (swapper);

  return TRUE;
}

static GstVulkanHandle *
new_semaphore (GstVulkanDevice * device, GError ** error)
{
  /* *INDENT-OFF* */
  VkSemaphoreCreateInfo semaphore_info = (VkSemaphoreCreateInfo) {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
      .pNext = NULL,
      .flags = 0,
  };
  /* *INDENT-ON* */
  VkSemaphore semaphore = { 0, };
  VkResult err = vkCreateSemaphore (device->device, &semaphore_info,
      NULL, &semaphore);
  if (gst_vulkan_error_to_g_error (err, error, "vkCreateSemaphore") < 0)
    return NULL;

  return gst_vulkan_handle_new_wrapped (device,
      GST_VULKAN_HANDLE_TYPE_SEMAPHORE, semaphore,
      gst_vulkan_handle_free_semaphore, NULL);
}

static GstVulkanHandle *
_render_buffer_for_present (GstVulkanSwapper * swapper, guint32 swap_idx,
    GstBuffer * buffer, GstVulkanHandle * acquire_semaphore, GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstVulkanBarrierState *barriers;
  GstMemory *in_mem;
  GstVulkanImageMemory *swap_img;
  GstVulkanCommandBuffer *cmd_buf;
  GstVulkanHandle *present_semaphore = NULL;
  GstVideoRectangle src;

  g_return_val_if_fail (priv->swap_chain_images &&
      swap_idx < priv->n_swap_chain_images, NULL);
  swap_img = priv->swap_chain_images[swap_idx];

again:
  if (!gst_vulkan_operation_begin (swapper->exec, error))
    return NULL;

  cmd_buf = swapper->exec->cmd_buf;
  barriers = gst_vulkan_operation_get_barriers (swapper->exec);

  gst_vulkan_barrier_state_add_image_barrier (barriers, swap_img,
      VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, NULL);

  gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf, 0);

  src.x = src.y = 0;
  src.w = priv->dar_width;
  src.h = priv->dar_height;

  g_assert (priv->surface_location.w ==
      gst_vulkan_image_memory_get_width (swap_img));
  g_assert (priv->surface_location.h ==
      gst_vulkan_image_memory_get_height (swap_img));

  if (priv->force_aspect_ratio) {
    gst_video_sink_center_rect (src, priv->surface_location,
        &priv->display_rect, priv->force_aspect_ratio);
  } else {
    priv->display_rect = priv->surface_location;
  }

  GST_TRACE_OBJECT (swapper, "rendering into result rectangle %ux%u+%u,%u "
      "src %ux%u dst %ux%u", priv->display_rect.w, priv->display_rect.h,
      priv->display_rect.x, priv->display_rect.y, src.w, src.h,
      priv->surface_location.w, priv->surface_location.h);

  in_mem = gst_buffer_peek_memory (buffer, 0);
  {
    GstVulkanImageMemory *img_mem = (GstVulkanImageMemory *) in_mem;
    /* *INDENT-OFF* */
    VkImageBlit blit = {
        .srcSubresource = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
        .srcOffsets = {
            {0, 0, 0},
            {GST_VIDEO_INFO_WIDTH (&priv->v_info), GST_VIDEO_INFO_HEIGHT (&priv->v_info), 1},
        },
        .dstSubresource = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .mipLevel = 0,
            .baseArrayLayer = 0,
            .layerCount = 1,
        },
        .dstOffsets = {
            {priv->display_rect.x, priv->display_rect.y, 0},
            {priv->display_rect.x + priv->display_rect.w, priv->display_rect.y + priv->display_rect.h, 1},
        },
    };
    VkClearColorValue clear = {{0.0, 0.0, 0.0, 1.0}};
    VkImageSubresourceRange clear_range = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .baseMipLevel = 0,
        .levelCount = 1,
        .baseArrayLayer = 0,
        .layerCount = 1,
    };
    /* *INDENT-ON* */

    gst_vulkan_barrier_state_add_image_barrier (barriers, img_mem,
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        NULL);

    gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf, 0);

    vkCmdClearColorImage (cmd_buf->cmd, swap_img->image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &clear_range);

    gst_vulkan_barrier_state_add_image_barrier (barriers, swap_img,
        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        NULL);
    gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf, 0);

    vkCmdBlitImage (cmd_buf->cmd, img_mem->image,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, swap_img->image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
  }

  gst_vulkan_barrier_state_add_image_barrier (barriers, swap_img,
      VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0,
      VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, NULL);
  gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf, 0);

  if (!(present_semaphore = new_semaphore (swapper->device, error)))
    return NULL;

  gst_vulkan_operation_add_wait_semaphore (swapper->exec,
      gst_vulkan_handle_ref (acquire_semaphore),
      VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT);
  gst_vulkan_operation_add_signal_semaphore (swapper->exec,
      gst_vulkan_handle_ref (present_semaphore),
      VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);

  if (!gst_vulkan_operation_end (swapper->exec, error)) {
    if (g_error_matches (*error, GST_VULKAN_ERROR, VK_ERROR_OUT_OF_DATE_KHR)) {
      GST_DEBUG_OBJECT (swapper, "Detected a synchronisation hazard, retrying");
      g_clear_error (error);
      goto again;
    }
    gst_clear_vulkan_handle (&present_semaphore);
    return NULL;
  }

  return present_semaphore;
}

static gboolean
_render_buffer_unlocked (GstVulkanSwapper * swapper,
    GstBuffer * buffer, GError ** error)
{
  GstVulkanSwapperPrivate *priv = GET_PRIV (swapper);
  GstVulkanHandle *acquire_semaphore = NULL, *present_semaphore = NULL;
  GstVulkanFence *acquire_fence = NULL, *render_fence = NULL;
  VkPresentInfoKHR present;
  guint32 swap_idx;
  VkResult err, present_err = VK_SUCCESS;

  _gc_retired_swapchains (swapper);

  if (!buffer) {
    g_set_error (error, GST_VULKAN_ERROR,
        VK_ERROR_INITIALIZATION_FAILED, "Invalid buffer");
    goto error;
  }

  if (g_atomic_int_get (&priv->to_quit)) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_SURFACE_LOST_KHR,
        "Output window was closed");
    goto error;
  }

  if (priv->needs_swapchain_resize || !priv->swap_chain_images) {
    if (!_swapchain_resize (swapper, error))
      goto error;
    priv->needs_swapchain_resize = FALSE;
  }

  gst_buffer_replace (&priv->current_buffer, buffer);

reacquire:
  if (!(acquire_semaphore = new_semaphore (swapper->device, error)))
    goto error;

  acquire_fence = gst_vulkan_device_create_fence (swapper->device, error);
  if (!acquire_fence)
    goto error;

  err =
      priv->AcquireNextImageKHR (swapper->device->device,
      priv->swap_chain, -1, acquire_semaphore->handle, acquire_fence->fence,
      &swap_idx);
  if (err == VK_SUCCESS || err == VK_SUBOPTIMAL_KHR) {
    g_ptr_array_add (priv->swap_chain_fences,
        gst_vulkan_fence_ref (acquire_fence));
    /* Even a suboptimal acquisition signals its semaphore asynchronously. */
    gst_vulkan_trash_list_add (priv->trash_list,
        gst_vulkan_trash_list_acquire (priv->trash_list, acquire_fence,
            gst_vulkan_trash_mini_object_unref,
            (GstMiniObject *) gst_vulkan_handle_ref (acquire_semaphore)));
    _swapchain_image_acquired (swapper, swap_idx, acquire_fence);
  }
  gst_vulkan_fence_unref (acquire_fence);
  acquire_fence = NULL;

  if (err == VK_ERROR_OUT_OF_DATE_KHR
#ifdef __APPLE__
      /* With MoltenVK we need to treat VK_SUBOPTIMAL_KHR as an error,
       * otherwise it can produce broken output (e.g. just a solid color) */
      || err == VK_SUBOPTIMAL_KHR
#endif
      ) {
    GST_DEBUG_OBJECT (swapper, "swapchain is %s, recreating",
        err == VK_ERROR_OUT_OF_DATE_KHR ? "out of date" : "suboptimal");

    gst_clear_vulkan_handle (&acquire_semaphore);

    if (!_swapchain_resize (swapper, error))
      goto error;
    goto reacquire;
  } else if (gst_vulkan_error_to_g_error (err, error,
          "vkAcquireNextImageKHR") < 0) {
    goto error;
  }

  if (!(present_semaphore =
          _render_buffer_for_present (swapper, swap_idx, buffer,
              acquire_semaphore, error)))
    goto error;
  gst_clear_vulkan_handle (&acquire_semaphore);
  render_fence = gst_vulkan_operation_get_last_fence (swapper->exec);
  g_ptr_array_add (priv->swap_chain_fences, render_fence);
  gst_vulkan_trash_list_add (priv->trash_list,
      gst_vulkan_trash_list_acquire (priv->trash_list, render_fence,
          gst_vulkan_trash_mini_object_unref,
          (GstMiniObject *) gst_buffer_ref (buffer)));

  /* Retain the semaphore until this image is acquired again, or until the
   * retired swapchain's presentation has completed. */
  priv->present_semaphores[swap_idx] = present_semaphore;
  if (priv->first_presented_image == G_MAXUINT32)
    priv->first_presented_image = swap_idx;

  /* *INDENT-OFF* */
  present = (VkPresentInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
      .pNext = NULL,
      .waitSemaphoreCount = 1,
      .pWaitSemaphores = &present_semaphore->handle,
      .swapchainCount = 1,
      .pSwapchains = &priv->swap_chain,
      .pImageIndices = &swap_idx,
      .pResults = &present_err,
  };
  /* *INDENT-ON* */

  GstVulkanCommandPool *cmd_pool =
      gst_vulkan_operation_get_command_pool (swapper->exec);
  gst_vulkan_queue_submit_lock (cmd_pool->queue);
  err = priv->QueuePresentKHR (cmd_pool->queue->queue, &present);
  gst_vulkan_queue_submit_unlock (cmd_pool->queue);

  present_semaphore = NULL;

  if (err == VK_ERROR_OUT_OF_DATE_KHR
#ifdef __APPLE__
      /* QueuePresentKHR can also return VK_SUBOPTIMAL_KHR */
      || err == VK_SUBOPTIMAL_KHR
#endif
      || present_err == VK_ERROR_OUT_OF_DATE_KHR) {
    GST_DEBUG_OBJECT (swapper, "out of date frame submitted");

    if (!_swapchain_resize (swapper, error))
      goto error;
  } else if (gst_vulkan_error_to_g_error (err, error, "vkQueuePresentKHR") < 0) {
    goto error;
  }

  _gc_retired_swapchains (swapper);

  return TRUE;

error:
  {
    gst_clear_vulkan_handle (&acquire_semaphore);
    gst_clear_vulkan_handle (&present_semaphore);
    if (acquire_fence)
      gst_vulkan_fence_unref (acquire_fence);
    return FALSE;
  }
}

gboolean
gst_vulkan_swapper_render_buffer (GstVulkanSwapper * swapper,
    GstBuffer * buffer, GError ** error)
{
  GstMemory *mem;
  gboolean ret;

  mem = gst_buffer_peek_memory (buffer, 0);
  if (!mem) {
    g_set_error_literal (error, GST_VULKAN_ERROR, VK_ERROR_FORMAT_NOT_SUPPORTED,
        "Buffer has no memory");
    return FALSE;
  }
  if (!gst_is_vulkan_image_memory (mem)) {
    g_set_error_literal (error, GST_VULKAN_ERROR, VK_ERROR_FORMAT_NOT_SUPPORTED,
        "Incorrect memory type");
    return FALSE;
  }

  RENDER_LOCK (swapper);
  ret = _render_buffer_unlocked (swapper, buffer, error);
  RENDER_UNLOCK (swapper);

  return ret;
}

static void
_on_window_draw (GstVulkanWindow * window, gpointer data)
{
  GstVulkanSwapper *swapper = g_weak_ref_get ((GWeakRef *) data);
  GstVulkanSwapperPrivate *priv;
  GError *error = NULL;

  if (!swapper)
    return;

  priv = GET_PRIV (swapper);

  RENDER_LOCK (swapper);
  if (priv->current_buffer && !priv->needs_swapchain_resize) {
    /* TODO: perform some rate limiting of the number of redraw events */
    if (!_render_buffer_unlocked (swapper, priv->current_buffer, &error))
      GST_ERROR_OBJECT (swapper, "Failed to redraw buffer %p %s",
          priv->current_buffer, error->message);
    g_clear_error (&error);
  } else {
    GST_DEBUG_OBJECT (swapper, "No buffer to render");
  }
  RENDER_UNLOCK (swapper);

  g_object_unref (swapper);
}

static void
_on_window_resize (GstVulkanWindow * window, guint width, guint height,
    gpointer data)
{
  GstVulkanSwapper *swapper = g_weak_ref_get ((GWeakRef *) data);
  GstVulkanSwapperPrivate *priv;
  GError *error = NULL;

  if (!swapper)
    return;

  priv = GET_PRIV (swapper);

  RENDER_LOCK (swapper);
  /* Fixed-extent surfaces can only be recreated after caps have been
   * negotiated; resizes emitted before that must not allocate a swapchain. */
  if (priv->any_current_extent || priv->caps) {
    if (!_swapchain_resize (swapper, &error))
      GST_ERROR_OBJECT (swapper, "Failed to resize swapchain: %s",
          error->message);
    g_clear_error (&error);
  }
  RENDER_UNLOCK (swapper);

  g_object_unref (swapper);
}

/**
 * gst_vulkan_swapper_get_surface_rectangles:
 * @swapper: a #GstVulkanSwapper
 * @input_image: (out) (nullable): The #GstVideoRectangle for the configured
 *      caps modified for DAR.
 * @surface_location: (out) (nullable): The #GstVideoRectangle for where the
 *      output surface is located relative to its parent
 * @display_rect: (out) (nullable): The #GstVideoRectangle for where the input
 *      images are placed inside @surface_location
 *
 * Since: 1.18
 */
void
gst_vulkan_swapper_get_surface_rectangles (GstVulkanSwapper * swapper,
    GstVideoRectangle * input_image, GstVideoRectangle * surface_location,
    GstVideoRectangle * display_rect)
{
  GstVulkanSwapperPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_SWAPPER (swapper));

  priv = GET_PRIV (swapper);

  RENDER_LOCK (swapper);
  if (input_image) {
    input_image->x = input_image->y = 0;
    input_image->w = priv->dar_width;
    input_image->h = priv->dar_height;
  }

  if (surface_location) {
    *surface_location = priv->surface_location;
  }

  if (display_rect) {
    *display_rect = priv->display_rect;
  }
  RENDER_UNLOCK (swapper);
}

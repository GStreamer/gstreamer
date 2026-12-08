/* GStreamer
 * Copyright (C) 2026 Azat Nurgaliev <azat.nurg@gmail.com>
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

#ifdef HAVE_GST_VULKAN

#include "gstamfvkcommon.h"
#include "gstamfutils.h"
#include "gstvkamfextensions.h"

#include <core/Compute.h>
#include <core/Version.h>
#include <string.h>
#include <mutex>

/* *INDENT-OFF* */
using namespace amf;
/* *INDENT-ON* */

#ifndef GST_DISABLE_GST_DEBUG
#define GST_CAT_DEFAULT ensure_debug_category ()
static GstDebugCategory *
ensure_debug_category (void)
{
  static GstDebugCategory *cat = nullptr;
  static std::once_flag once_flag;

  /* *INDENT-OFF* */
  std::call_once (once_flag, [&]() {
    cat = _gst_debug_category_new ("amfvkcommon", 0,
        "AMF Vulkan interop utils");
  });
  /* *INDENT-ON* */

  return cat;
}
#endif /* GST_DISABLE_GST_DEBUG */

/* AMF's converter and scaler bind source and destination as storage
 * images (per-plane R8/R8G8 views), so imported images need STORAGE
 * usage and the MUTABLE_FORMAT/EXTENDED_USAGE create flags. */
#define GST_AMF_VK_REQUIRED_USAGE \
  (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | \
   VK_IMAGE_USAGE_STORAGE_BIT)

#define GST_AMF_VK_REQUIRED_IMG_FLAGS \
  (VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT | VK_IMAGE_CREATE_EXTENDED_USAGE_BIT)

/* Handle type the image memory must be exportable as for AMF to import
 * it. AMF requests the device extensions for both (gstvkamfextensions.h). */
#ifdef G_OS_WIN32
#define GST_AMF_VK_EXPORT_MEMORY_HANDLE_TYPE \
  VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT
#else
#define GST_AMF_VK_EXPORT_MEMORY_HANDLE_TYPE \
  VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT
#endif

#ifdef G_OS_WIN32
#define GST_AMF_VK_EXPORT_SEMAPHORE_HANDLE_TYPE \
  VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_WIN32_BIT
#else
#define GST_AMF_VK_EXPORT_SEMAPHORE_HANDLE_TYPE \
  VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT
#endif

/* Timeout for host waits on GPU sync objects shared with AMF, so a stuck
 * GPU makes us fail the frame's zero-copy path instead of hanging. */
#define GST_AMF_VK_SYNC_WAIT_TIMEOUT_NS G_GUINT64_CONSTANT (1000000000)

static void gst_amf_vk_sync_back_released (GstAmfVkPrivate * vk);

/**
 * gst_amf_vk_attach_requested_extensions_context:
 * @element: a #GstElement
 *
 * Advertises to neighbouring elements the Vulkan instance/device extensions
 * AMF wants enabled on the shared instance/device.
 *
 * Since: 1.30
 */
void
gst_amf_vk_attach_requested_extensions_context (GstElement * element)
{
  GstContext *vk_inst_ctx =
      gst_vulkan_requested_instance_extensions_context_new ();
  GstContext *vk_dev_ctx =
      gst_vulkan_requested_device_extensions_context_new ();

#define AMF_VK_PUSH_INSTANCE(name) \
  gst_vulkan_requested_extensions_context_add (vk_inst_ctx, name);
#define AMF_VK_PUSH_DEVICE(name) \
  gst_vulkan_requested_extensions_context_add (vk_dev_ctx, name);
  AMF_VK_INSTANCE_EXTENSION_NAMES (AMF_VK_PUSH_INSTANCE);
  AMF_VK_DEVICE_EXTENSION_NAMES (AMF_VK_PUSH_DEVICE);
#undef AMF_VK_PUSH_INSTANCE
#undef AMF_VK_PUSH_DEVICE

  gst_element_set_context (element, vk_inst_ctx);
  gst_element_set_context (element, vk_dev_ctx);
  gst_context_unref (vk_inst_ctx);
  gst_context_unref (vk_dev_ctx);
}

static GstVideoFormat
gst_amf_vk_amf_format_to_video_format (AMF_SURFACE_FORMAT amf_fmt)
{
  switch (amf_fmt) {
    case AMF_SURFACE_NV12:
      return GST_VIDEO_FORMAT_NV12;
    case AMF_SURFACE_P010:
      return GST_VIDEO_FORMAT_P010_10LE;
    default:
      break;
  }
  return GST_VIDEO_FORMAT_UNKNOWN;
}

/* AMF needs a single multi-planar VkImage. Per-plane R8/R8G8 images make
 * it sample a missing plane and page-fault. */
static gboolean
gst_amf_vk_is_multiplanar_format (VkFormat fmt, AMF_SURFACE_FORMAT amf_fmt)
{
  const GstVulkanFormatMap *map;
  GstVideoFormat video_fmt;

  video_fmt = gst_amf_vk_amf_format_to_video_format (amf_fmt);
  if (video_fmt == GST_VIDEO_FORMAT_UNKNOWN)
    return FALSE;

  map = gst_vulkan_format_get_map (video_fmt);
  if (!map || map->vkfrmt == VK_FORMAT_UNDEFINED)
    return FALSE;

  return fmt == map->vkfrmt;
}

/**
 * gst_amf_vk_private_init:
 * @vk: a #GstAmfVkPrivate
 *
 * Zeroes @vk's runtime fields, keeps device_index.
 *
 * Since: 1.30
 */
void
gst_amf_vk_private_init (GstAmfVkPrivate * vk)
{
  vk->instance = nullptr;
  vk->device = nullptr;
  vk->amf_device = nullptr;
  vk->queue = nullptr;
  vk->use_timeline_semaphores = FALSE;
  vk->input_exec = nullptr;
}

/* Lets AMF use our Vulkan device: needs a new enough AMF runtime and a
 * compute queue on @vk->device, which must already be set.
 *
 * Returns: %FALSE if zero-copy is unavailable, @vk->amf_device stays %NULL
 */
static gboolean
gst_amf_vk_prepare_zero_copy_device (GstAmfVkPrivate * vk,
    GstElement * element, AMFContext * context)
{
  AMF_RESULT result;
  guint32 compute_queue_index;
  guint64 amf_version = gst_amf_get_version ();
  GstVulkanQueue *compute_queue;

  if (amf_version < GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION) {
    GST_WARNING_OBJECT (element,
        "Vulkan zero-copy path unavailable: AMF runtime version "
        GST_AMF_VERSION_FORMAT " is older than the required "
        GST_AMF_VERSION_FORMAT "; falling back to AMF-managed Vulkan device",
        GST_AMF_VERSION_ARGS (amf_version),
        GST_AMF_VERSION_ARGS (GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION));
    return FALSE;
  }

  compute_queue =
      gst_vulkan_device_select_queue (vk->device, VK_QUEUE_COMPUTE_BIT);
  if (!compute_queue) {
    GST_WARNING_OBJECT (element,
        "No Vulkan compute queue found on selected device, falling back to "
        "AMF-managed Vulkan device");
    return FALSE;
  }
  compute_queue_index = compute_queue->index;
  gst_object_unref (compute_queue);

  result = context->SetProperty (AMF_CONTEXT_VULKAN_COMPUTE_QUEUE,
      (amf_int64) compute_queue_index);
  if (result != AMF_OK) {
    GST_WARNING_OBJECT (element,
        "Failed to set AMF compute queue index %" G_GUINT32_FORMAT,
        compute_queue_index);
  }

  result = context->SetProperty (AMF_CONTEXT_VULKAN_USE_TIMELINE_SEMAPHORES,
      (amf_bool) true);
  vk->use_timeline_semaphores = (result == AMF_OK);
  if (!vk->use_timeline_semaphores) {
    GST_WARNING_OBJECT (element,
        "Failed to enable AMF Vulkan timeline semaphores, result %"
        GST_AMF_RESULT_FORMAT "; falling back to host waits",
        GST_AMF_RESULT_ARGS (result));
  }

  vk->amf_device = (AMFVulkanDevice *) g_malloc0 (sizeof (AMFVulkanDevice));
  vk->amf_device->cbSizeof = sizeof (AMFVulkanDevice);
  vk->amf_device->pNext = nullptr;
  vk->amf_device->hInstance = vk->device->instance->instance;
  vk->amf_device->hPhysicalDevice = vk->device->physical_device->device;
  vk->amf_device->hDevice = vk->device->device;

  return TRUE;
}

struct GstAmfVkFindQueueData
{
  VkQueue handle;
  GstVulkanQueue *queue;
};

static gboolean
gst_amf_vk_match_queue (GstVulkanDevice * device, GstVulkanQueue * queue,
    GstAmfVkFindQueueData * data)
{
  if (queue->queue != data->handle)
    return TRUE;

  data->queue = (GstVulkanQueue *) gst_object_ref (queue);
  return FALSE;
}

/* Finds the GstVulkanQueue for the VkQueue AMF really submits to, since AMF
 * may ignore AMF_CONTEXT_VULKAN_COMPUTE_QUEUE for an external device. A
 * neighbour's queue object is preferred, so its submit lock is shared.
 *
 * Returns: (transfer full) (nullable): %NULL if AMF's queue isn't one
 *     GStreamer opened, so nothing else submits to it */
static GstVulkanQueue *
gst_amf_vk_find_amf_queue (GstElement * element, GstVulkanDevice * device,
    AMFContext * context)
{
  AMFComputePtr compute;
  GstAmfVkFindQueueData data = { VK_NULL_HANDLE, nullptr };

  context->GetCompute (AMF_MEMORY_VULKAN, &compute);
  if (compute)
    data.handle = (VkQueue) compute->GetNativeCommandQueue ();

  if (!data.handle) {
    GST_WARNING_OBJECT (element, "Couldn't get AMF's Vulkan queue, assuming "
        "the requested compute queue");
    return gst_vulkan_device_select_queue (device, VK_QUEUE_COMPUTE_BIT);
  }

  if (gst_vulkan_queue_run_context_query (element, &data.queue)) {
    if (data.queue->device == device && data.queue->queue == data.handle) {
      GST_DEBUG_OBJECT (element, "Sharing AMF's queue with peer elements");
      return data.queue;
    }
    gst_clear_object (&data.queue);
  }

  gst_vulkan_device_foreach_queue (device,
      (GstVulkanDeviceForEachQueueFunc) gst_amf_vk_match_queue, &data);

  if (data.queue) {
    GST_DEBUG_OBJECT (element, "AMF uses queue family %u index %u",
        data.queue->family, data.queue->index);
  } else {
    GST_INFO_OBJECT (element, "AMF's queue %p is not opened by GStreamer",
        data.handle);
  }

  return data.queue;
}

/* Gets the shared Vulkan instance and device and binds them to @context.
 * amf_device stays %NULL if zero-copy is unavailable.
 *
 * Returns: %FALSE on failure, @vk is cleared then
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_open_context (GstAmfVkPrivate * vk, GstElement * element,
    AMFContext * context)
{
  AMF_RESULT result;

  if (!gst_vulkan_ensure_element_data (element, nullptr, &vk->instance)) {
    GST_ERROR_OBJECT (element, "Failed to retrieve Vulkan instance");
    return FALSE;
  }

  if (!gst_vulkan_ensure_element_device (element, vk->instance, &vk->device,
          vk->device_index)) {
    GST_ERROR_OBJECT (element, "Failed to retrieve Vulkan device");
    gst_clear_object (&vk->instance);
    return FALSE;
  }

  if (gst_amf_vk_prepare_zero_copy_device (vk, element, context)) {
    result = AMFContext1Ptr (context)->InitVulkan (vk->amf_device);
  } else {
    result = AMFContext1Ptr (context)->InitVulkan (NULL);
  }

  if (result != AMF_OK) {
    GST_ERROR_OBJECT (element, "Failed to init AMF Vulkan context, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    gst_amf_vk_private_clear (vk);
    return FALSE;
  }

  /* Only a shared device can share a queue with AMF. */
  if (vk->amf_device)
    vk->queue = gst_amf_vk_find_amf_queue (element, vk->device, context);

  return TRUE;
}

/**
 * gst_amf_vk_private_clear:
 * @vk: a #GstAmfVkPrivate
 *
 * Releases everything gst_amf_vk_open_context() acquired.
 *
 * Since: 1.30
 */
void
gst_amf_vk_private_clear (GstAmfVkPrivate * vk)
{
  /* AMF released all input surfaces in Terminate(). */
  gst_amf_vk_sync_back_released (vk);

  gst_clear_object (&vk->input_exec);
  gst_clear_object (&vk->queue);
  g_clear_pointer (&vk->amf_device, g_free);
  gst_clear_object (&vk->device);
  gst_clear_object (&vk->instance);
}

/**
 * gst_amf_vk_lock:
 * @vk: a #GstAmfVkPrivate
 *
 * Locks the queue shared with AMF for an AMF call that may submit to it.
 * No-op if AMF runs on its own device. Not recursive: no GStreamer submit
 * to that queue may happen until gst_amf_vk_unlock().
 *
 * Since: 1.30
 */
void
gst_amf_vk_lock (GstAmfVkPrivate * vk)
{
  if (vk->queue)
    gst_vulkan_queue_submit_lock (vk->queue);
}

/**
 * gst_amf_vk_unlock:
 * @vk: a #GstAmfVkPrivate
 *
 * Unlocks what gst_amf_vk_lock() locked, then syncs back input surfaces AMF
 * released meanwhile.
 *
 * Since: 1.30
 */
void
gst_amf_vk_unlock (GstAmfVkPrivate * vk)
{
  if (vk->queue)
    gst_vulkan_queue_submit_unlock (vk->queue);

  gst_amf_vk_sync_back_released (vk);
}

/**
 * gst_amf_vk_set_context:
 * @element: a #GstElement
 * @context: a #GstContext
 * @vk: a #GstAmfVkPrivate
 *
 * Handles a #GstContext set on @element, resolving @vk's instance from it.
 *
 * Since: 1.30
 */
void
gst_amf_vk_set_context (GstElement * element, GstContext * context,
    GstAmfVkPrivate * vk)
{
  gst_vulkan_handle_set_context (element, context, nullptr, &vk->instance);
}

/**
 * gst_amf_vk_handle_context_query:
 * @element: a #GstElement
 * @query: a %GST_QUERY_CONTEXT #GstQuery
 * @direction: the pad direction @query arrived on
 * @vk: a #GstAmfVkPrivate
 *
 * Answers queries for the Vulkan extensions AMF needs and, once known, for
 * the instance and device.
 *
 * Returns: %TRUE if @query was answered
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_handle_context_query (GstElement * element, GstQuery * query,
    GstPadDirection direction, GstAmfVkPrivate * vk)
{
  /* The extensions context goes to the opposite pad. */
  GstPadDirection requested_dir =
      (direction == GST_PAD_SINK) ? GST_PAD_SRC : GST_PAD_SINK;

  if (gst_vulkan_requested_extensions_handle_context_query (element, query,
          requested_dir, vk->instance))
    return TRUE;

  if (vk->instance && vk->device
      && gst_vulkan_handle_context_query (element, query, nullptr,
          vk->instance, vk->device))
    return TRUE;

  /* Lets peers submit through our queue object, sharing its submit lock with
   * AMF calls. */
  if (gst_vulkan_queue_handle_context_query (element, query, vk->queue))
    return TRUE;

  return FALSE;
}

/**
 * gst_amf_vk_buffer_is_importable:
 * @element: a #GstElement
 * @buffer: a #GstBuffer
 * @vk: a #GstAmfVkPrivate
 * @amf_fmt: the AMF surface format @buffer holds
 *
 * Checks @buffer is one multi-planar image on our device, with the usage,
 * flags and export handle type gst_amf_vk_create_surface() needs.
 *
 * Returns: %TRUE if @buffer can be imported directly
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_buffer_is_importable (GstElement * element, GstBuffer * buffer,
    GstAmfVkPrivate * vk, AMF_SURFACE_FORMAT amf_fmt)
{
  GstMemory *mem = gst_buffer_peek_memory (buffer, 0);
  GstVulkanImageMemory *vk_mem;

  if (!mem || !gst_is_vulkan_image_memory (mem))
    return FALSE;

  if (vk->amf_device == nullptr) {
    GST_LOG_OBJECT (element, "Vulkan image input but zero-copy path is "
        "disabled; using host copy");
    return FALSE;
  }

  vk_mem = (GstVulkanImageMemory *) mem;

  {
    guint n_mem = gst_buffer_n_memory (buffer);
    VkFormat vk_fmt = vk_mem->create_info.format;
    VkImageUsageFlags vk_usage = vk_mem->create_info.usage;
    VkImageCreateFlags vk_img_flags = vk_mem->create_info.flags;
    VkImageUsageFlags missing_usage = GST_AMF_VK_REQUIRED_USAGE & ~vk_usage;
    VkImageCreateFlags missing_flags =
        GST_AMF_VK_REQUIRED_IMG_FLAGS & ~vk_img_flags;
    gboolean same_device = (vk_mem->device == vk->device);
    gboolean single_mem = (n_mem == 1);
    gboolean fmt_ok = gst_amf_vk_is_multiplanar_format (vk_fmt, amf_fmt);
    gboolean usage_ok = (missing_usage == 0);
    gboolean flags_ok = (missing_flags == 0);
    gboolean exportable_ok =
        (vk_mem->exportable_handle_types & GST_AMF_VK_EXPORT_MEMORY_HANDLE_TYPE)
        != 0;

    GST_DEBUG_OBJECT (element,
        "Vulkan input: n_mem=%u vk_fmt=%d usage=0x%x flags=0x%x same_device=%d "
        "fmt_ok=%d usage_ok=%d flags_ok=%d exportable_ok=%d",
        n_mem, (int) vk_fmt, (guint) vk_usage, (guint) vk_img_flags,
        same_device, fmt_ok, usage_ok, flags_ok, exportable_ok);

    if (same_device && single_mem && fmt_ok && usage_ok && flags_ok
        && exportable_ok)
      return TRUE;
  }

  GST_LOG_OBJECT (element,
      "Vulkan input buffer not importable by AMF; using host copy");
  return FALSE;
}

/* Host-waits on the input image's timeline semaphores, since AMF does not
 * sync with our queues on this path. Returns FALSE if the image can't be
 * confirmed ready (no semaphore, no vkWaitSemaphores, or timeout). */
static gboolean
gst_amf_vk_wait_input_buffer (GstElement * element, GstBuffer * buffer,
    GstVulkanImageMemory * vk_mem)
{
  guint i, n_mems = gst_buffer_n_memory (buffer);
  VkSemaphore semaphores[GST_VIDEO_MAX_PLANES];
  guint64 values[GST_VIDEO_MAX_PLANES];
  guint n_sems = 0;

  for (i = 0; i < n_mems && n_sems < G_N_ELEMENTS (semaphores); i++) {
    GstMemory *m = gst_buffer_peek_memory (buffer, i);
    GstVulkanImageMemory *vm;
    if (!gst_is_vulkan_image_memory (m))
      continue;
    vm = (GstVulkanImageMemory *) m;
    if (!vm->timeline_semaphore)
      continue;
    gst_vulkan_timeline_semaphore_lock (vm->timeline_semaphore);
    semaphores[n_sems] =
        (VkSemaphore) vm->timeline_semaphore->semaphore->handle;
    values[n_sems] =
        gst_vulkan_timeline_semaphore_peek_unlocked (vm->timeline_semaphore);
    gst_vulkan_timeline_semaphore_unlock (vm->timeline_semaphore);
    n_sems++;
  }

  if (n_sems == 0) {
    GST_WARNING_OBJECT (element,
        "no timeline semaphores available; cannot confirm the input image "
        "is ready");
    return FALSE;
  }

  {
    typedef VkResult (VKAPI_PTR * PFN_vkWaitSemaphoresKHR_t)
      (VkDevice, const VkSemaphoreWaitInfo *, uint64_t);
    /* Per device, so not cached. */
    PFN_vkWaitSemaphoresKHR_t vk_wait_semaphores = (PFN_vkWaitSemaphoresKHR_t)
        gst_vulkan_device_get_proc_address (vk_mem->device, "vkWaitSemaphores");
    if (!vk_wait_semaphores) {
      vk_wait_semaphores = (PFN_vkWaitSemaphoresKHR_t)
          gst_vulkan_device_get_proc_address (vk_mem->device,
          "vkWaitSemaphoresKHR");
    }

    if (!vk_wait_semaphores) {
      /* Not expected: the memory only has a timeline semaphore when the API
       * that provides this entrypoint is present. */
      GST_WARNING_OBJECT (element,
          "timeline semaphores present but vkWaitSemaphores unavailable; "
          "cannot confirm the input image is ready");
      return FALSE;
    }

    VkSemaphoreWaitInfo wait_info = { };
    wait_info.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
    wait_info.semaphoreCount = n_sems;
    wait_info.pSemaphores = semaphores;
    wait_info.pValues = values;

    VkResult vkres = vk_wait_semaphores (vk_mem->device->device,
        &wait_info, GST_AMF_VK_SYNC_WAIT_TIMEOUT_NS);
    GST_TRACE_OBJECT (element, "host-wait: vkWaitSemaphores n=%u -> %d",
        n_sems, (int) vkres);
    if (vkres != VK_SUCCESS) {
      GST_WARNING_OBJECT (element,
          "vkWaitSemaphores returned %d; input image not confirmed ready",
          (int) vkres);
      return FALSE;
    }
  }

  return TRUE;
}

/* From AMF_SURFACE_USAGE_BITS in core/Surface.h. An AMF bit is set only
 * if all of its Vulkan bits are. INPUT_ATTACHMENT is left out since
 * multi-planar YUV formats can't be attachments. */
/* *INDENT-OFF* */
static const struct
{
  AMF_SURFACE_USAGE_BITS amf_usage;
  VkImageUsageFlags vk_usage;
} gst_amf_vk_usage_map[] = {
  {AMF_SURFACE_USAGE_SHADER_RESOURCE, VK_IMAGE_USAGE_SAMPLED_BIT},
  {AMF_SURFACE_USAGE_RENDER_TARGET, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT},
  {AMF_SURFACE_USAGE_UNORDERED_ACCESS,
      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT},
  {AMF_SURFACE_USAGE_TRANSFER_SRC, VK_IMAGE_USAGE_TRANSFER_SRC_BIT},
  {AMF_SURFACE_USAGE_TRANSFER_DST, VK_IMAGE_USAGE_TRANSFER_DST_BIT},
#if defined(VK_KHR_video_decode_queue)
  {AMF_SURFACE_USAGE_DECODER_DST, VK_IMAGE_USAGE_VIDEO_DECODE_DST_BIT_KHR},
  {AMF_SURFACE_USAGE_DECODER_DPB, VK_IMAGE_USAGE_VIDEO_DECODE_DPB_BIT_KHR},
#endif
};
/* *INDENT-ON* */

static AMF_SURFACE_USAGE
gst_amf_vk_image_usage_to_amf_usage (VkImageUsageFlags usage)
{
  AMF_SURFACE_USAGE amf_usage = AMF_SURFACE_USAGE_NONE;

  for (guint i = 0; i < G_N_ELEMENTS (gst_amf_vk_usage_map); i++) {
    VkImageUsageFlags vk_usage = gst_amf_vk_usage_map[i].vk_usage;

    if ((usage & vk_usage) == vk_usage)
      amf_usage |= gst_amf_vk_usage_map[i].amf_usage;
  }

  if (amf_usage == AMF_SURFACE_USAGE_NONE)
    amf_usage = AMF_SURFACE_USAGE_DEFAULT;

  return amf_usage;
}

/* Used for input and output. Synchronization is up to the caller. */
static void
gst_amf_vk_fill_surface_desc (GstVulkanImageMemory * vk_mem,
    AMFVulkanSurface * desc)
{
  GstVulkanBarrierImageInfo barrier = { };

  gst_vulkan_image_memory_lock (vk_mem);
  gst_vulkan_image_memory_peek_barrier_unlocked (vk_mem, &barrier);
  gst_vulkan_image_memory_unlock (vk_mem);

  memset (desc, 0, sizeof (*desc));
  desc->cbSizeof = sizeof (*desc);
  desc->hImage = vk_mem->image;
  desc->hMemory = vk_mem->vk_mem ? vk_mem->vk_mem->mem_ptr : VK_NULL_HANDLE;
  desc->iSize = (amf_int64) vk_mem->requirements.size;
  desc->eFormat = (amf_uint32) vk_mem->create_info.format;
  desc->iWidth = (amf_int32) vk_mem->create_info.extent.width;
  desc->iHeight = (amf_int32) vk_mem->create_info.extent.height;
  desc->eCurrentLayout = (amf_uint32) barrier.image_layout;
  desc->eUsage =
      gst_amf_vk_image_usage_to_amf_usage (vk_mem->create_info.usage);
  desc->eAccess = AMF_MEMORY_CPU_NONE;
  desc->Sync.cbSizeof = sizeof (desc->Sync);
  desc->Sync.hSemaphore = VK_NULL_HANDLE;
  desc->Sync.bSubmitted = false;
  desc->Sync.hFence = VK_NULL_HANDLE;

  /* Drop the ref gst_vulkan_image_memory_peek_barrier_unlocked() took. */
  gst_vulkan_barrier_memory_info_clear (&barrier.parent);
}

/* Keeps the descriptor and timeline passed to
 * CreateSurfaceFromVulkanNative() and a ref on the buffer alive until AMF
 * releases the surface. AMF reads them until then, which with HQ rate
 * control can be as late as Terminate().
 *
 * AMF updates the timeline value and layout in place. After release they are
 * copied back to the memory, so the next user waits for AMF and
 * transitions from the right layout. The buffer ref is dropped only after
 * that, so the buffer can't be reused before. */
class GstAmfVkInputSurfaceHolder:public AMFSurfaceObserver
{
public:
  explicit GstAmfVkInputSurfaceHolder (GstAmfVkPrivate * vk, GstBuffer * buffer)
  :m_vk (vk), m_buffer (gst_buffer_ref (buffer))
  {
    memset (&desc, 0, sizeof (desc));
    memset (&timeline, 0, sizeof (timeline));
  }

  /* *INDENT-OFF* */
  virtual ~GstAmfVkInputSurfaceHolder ()
  {
    gst_buffer_unref (m_buffer);
  }

  /* May run with the queue submit lock held, or on an AMF thread that
   * thread waits for, so no memory locks here. Only queue for
   * gst_amf_vk_sync_back_released(). */
  void AMF_STD_CALL OnSurfaceDataRelease (AMFSurface * surface) override
  {
    GST_LOG ("input surface %p released, deferring sync-back of descriptor %p",
        surface, &desc);
    std::lock_guard < std::mutex > lk (m_vk->released_lock);
    m_vk->released.push_back (this);
  }
  /* *INDENT-ON* */

  /* Remember what AMF got, to detect its updates. */
  void Submitted ()
  {
    m_submitted_count = timeline.uiCount;
    m_submitted_layout = (VkImageLayout) desc.eCurrentLayout;
  }

  /* Must not be called with the queue submit lock held. */
  void SyncBack ()
  {
    GstVulkanImageMemory *vk_mem =
        (GstVulkanImageMemory *) gst_buffer_peek_memory (m_buffer, 0);
    VkImageLayout layout = (VkImageLayout) desc.eCurrentLayout;

    GST_LOG ("input sync-back: timeline %" G_GUINT64_FORMAT " -> %"
        G_GUINT64_FORMAT ", layout %d -> %d", m_submitted_count,
        (guint64) timeline.uiCount, (gint) m_submitted_layout, (gint) layout);

    if (desc.Sync.pNext == &timeline && vk_mem->timeline_semaphore
        && timeline.uiCount > m_submitted_count) {
      guint64 cur;

      gst_vulkan_timeline_semaphore_lock (vk_mem->timeline_semaphore);
      cur = gst_vulkan_timeline_semaphore_peek_unlocked
          (vk_mem->timeline_semaphore);
      if (timeline.uiCount > cur) {
        gst_vulkan_timeline_semaphore_compare_exchange_unlocked
            (vk_mem->timeline_semaphore, cur, timeline.uiCount);
      }
      gst_vulkan_timeline_semaphore_unlock (vk_mem->timeline_semaphore);
    }

    if (layout != m_submitted_layout && layout != VK_IMAGE_LAYOUT_UNDEFINED) {
      GstVulkanBarrierImageInfo old_info = { }, new_info = { };

      gst_vulkan_image_memory_lock (vk_mem);
      gst_vulkan_image_memory_peek_barrier_unlocked (vk_mem, &old_info);
      new_info = old_info;
      /* not an owned ref: cleared via old_info below, never via new_info */
      new_info.parent.queue = NULL;
      new_info.parent.pipeline_stages = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
      new_info.parent.access_flags = VK_ACCESS_SHADER_READ_BIT;
      new_info.image_layout = layout;
      gst_vulkan_image_memory_compare_exchange_barrier_unlocked (vk_mem,
          &old_info, &new_info);
      gst_vulkan_image_memory_unlock (vk_mem);
      /* Drop the ref gst_vulkan_image_memory_peek_barrier_unlocked() took. */
      gst_vulkan_barrier_memory_info_clear (&old_info.parent);
    }
  }

  AMFVulkanSurface desc;
  AMFVulkanTimeline timeline;

private:
  GstAmfVkPrivate * m_vk;
  GstBuffer *m_buffer;
  guint64 m_submitted_count = 0;
  VkImageLayout m_submitted_layout = VK_IMAGE_LAYOUT_UNDEFINED;
};

/* *INDENT-OFF* */
/* Syncs back and frees the input surfaces AMF released. The list is taken
 * first, so no memory lock is taken under released_lock. */
static void
gst_amf_vk_sync_back_released (GstAmfVkPrivate * vk)
{
  std::vector < GstAmfVkInputSurfaceHolder * >released;

  {
    std::lock_guard < std::mutex > lk (vk->released_lock);
    released.swap (vk->released);
  }

  for (auto holder:released) {
    holder->SyncBack ();
    delete holder;
  }
}
/* *INDENT-ON* */

/**
 * gst_amf_vk_create_surface:
 * @element: a #GstElement
 * @context: an AMF context
 * @vk: a #GstAmfVkPrivate
 * @buffer: a #GstBuffer accepted by gst_amf_vk_buffer_is_importable()
 * @surface: (out) (transfer full): the resulting AMF surface
 *
 * Imports @buffer's VkImage as an AMF input surface without copying. The
 * descriptor and a ref on @buffer are kept until AMF releases @surface.
 *
 * Returns: an AMF result code
 *
 * Since: 1.30
 */
AMF_RESULT
gst_amf_vk_create_surface (GstElement * element, AMFContext * context,
    GstAmfVkPrivate * vk, GstBuffer * buffer, AMFSurface ** surface)
{
  GstMemory *mem = gst_buffer_peek_memory (buffer, 0);
  GstVulkanImageMemory *vk_mem;
  GstAmfVkInputSurfaceHolder *holder;
  AMFVulkanSurface *desc;
  AMF_RESULT result;

  if (!mem || !gst_is_vulkan_image_memory (mem)
      || gst_buffer_n_memory (buffer) > 1) {
    GST_ERROR_OBJECT (element,
        "Input buffer is not a single VulkanImage memory");
    return AMF_INVALID_ARG;
  }

  vk_mem = (GstVulkanImageMemory *) mem;
  holder = new GstAmfVkInputSurfaceHolder (vk, buffer);
  desc = &holder->desc;
  gst_amf_vk_fill_surface_desc (vk_mem, desc);

  /* AMF waits on the timeline semaphore GPU-side. bSubmitted only applies
   * to binary semaphores, so it is left unset. */
  if (vk->use_timeline_semaphores && vk_mem->timeline_semaphore) {
    AMFVulkanTimeline *timeline = &holder->timeline;
    guint64 value;

    gst_vulkan_timeline_semaphore_lock (vk_mem->timeline_semaphore);
    value = gst_vulkan_timeline_semaphore_peek_unlocked
        (vk_mem->timeline_semaphore);
    gst_vulkan_timeline_semaphore_unlock (vk_mem->timeline_semaphore);

    timeline->cbSizeof = sizeof (*timeline);
    timeline->eExtensionType = AMF_VARIANT_TIMELINE_SEMAPHORE;
    timeline->pNext = nullptr;
    timeline->uiCount = value;

    desc->Sync.hSemaphore =
        (VkSemaphore) vk_mem->timeline_semaphore->semaphore->handle;
    desc->Sync.pNext = timeline;
  } else if (!gst_amf_vk_wait_input_buffer (element, buffer, vk_mem)) {
    GST_WARNING_OBJECT (element,
        "Input image could not be confirmed ready; not importing into AMF");
    delete holder;
    return AMF_FAIL;
  }

  holder->Submitted ();
  result = AMFContext1Ptr (context)->CreateSurfaceFromVulkanNative (desc,
      surface, holder);
  if (result != AMF_OK) {
    GST_WARNING_OBJECT (element,
        "CreateSurfaceFromVulkanNative failed, result %" GST_AMF_RESULT_FORMAT,
        GST_AMF_RESULT_ARGS (result));
    delete holder;
    return result;
  }

  GST_TRACE_OBJECT (element, "Input path: vulkan-native");
  return result;
}

/**
 * gst_amf_vk_new_pool:
 * @device: a #GstVulkanDevice
 * @caps: the pool's #GstCaps
 * @info: the pool's #GstVideoInfo
 *
 * Creates a configured, not yet active, exportable multi-planar pool for
 * AMF input or output.
 *
 * Returns: (transfer full) (nullable): the new #GstBufferPool
 *
 * Since: 1.30
 */
GstBufferPool *
gst_amf_vk_new_pool (GstVulkanDevice * device, GstCaps * caps,
    const GstVideoInfo * info)
{
  GstBufferPool *pool;
  GstStructure *config;

  pool = gst_vulkan_image_buffer_pool_new (device);
  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_add_option (config, GST_BUFFER_POOL_OPTION_VIDEO_META);
  gst_buffer_pool_config_add_option (config,
      GST_BUFFER_POOL_OPTION_VULKAN_IMAGE_MULTIPLANAR_YUV);
  gst_buffer_pool_config_add_option (config,
      GST_BUFFER_POOL_OPTION_VULKAN_IMAGE_FORCE_MULTIPLANAR_YUV);
  gst_vulkan_image_buffer_pool_config_set_export_handle_types (config,
      GST_AMF_VK_EXPORT_MEMORY_HANDLE_TYPE,
      GST_AMF_VK_EXPORT_SEMAPHORE_HANDLE_TYPE);
  gst_vulkan_image_buffer_pool_config_set_allocation_params (config,
      VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
      VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_IMAGE_LAYOUT_UNDEFINED, 0);
  gst_buffer_pool_config_set_params (config, caps,
      GST_VIDEO_INFO_SIZE (info), 0, 0);

  if (!gst_buffer_pool_set_config (pool, config)) {
    gst_object_unref (pool);
    return NULL;
  }

  return pool;
}

/* Source access for a barrier out of the layout AMF left its image in,
 * same as AMF's TransitionSurface sample. */
static VkAccessFlags
gst_amf_vk_src_access_for_layout (VkImageLayout layout)
{
  switch (layout) {
    case VK_IMAGE_LAYOUT_PREINITIALIZED:
      return VK_ACCESS_HOST_WRITE_BIT;
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
      return VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
      return VK_ACCESS_TRANSFER_READ_BIT;
    case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
      return VK_ACCESS_TRANSFER_WRITE_BIT;
    case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
      return VK_ACCESS_SHADER_READ_BIT;
    case VK_IMAGE_LAYOUT_GENERAL:
    default:
      /* AMF's VPP writes its output as a compute storage image. */
      return VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT;
  }
}

static AMFVulkanSurface *
gst_amf_vk_surface_get_native_desc (AMFSurface * surface)
{
  AMFPlane *plane0 = surface->GetPlaneAt (0);
  AMFVulkanView *view = plane0 ?
      (AMFVulkanView *) plane0->GetNative () : nullptr;

  return view ? view->pSurface : nullptr;
}

static void
gst_amf_vk_release_surface (GstVulkanDevice * device, gpointer user_data)
{
  static_cast < AMFSurface * >(user_data)->Release ();
}

/* Like gst_amf_vk_surface_get_native_desc(), but also checks the
 * descriptor size and image handle. */
static AMFVulkanSurface *
gst_amf_vk_get_valid_surface_desc (AMFSurface * surface)
{
  AMFVulkanSurface *amf_vk = gst_amf_vk_surface_get_native_desc (surface);

  if (!amf_vk || amf_vk->cbSizeof != sizeof (AMFVulkanSurface)
      || amf_vk->hImage == VK_NULL_HANDLE)
    return nullptr;

  return amf_vk;
}

/* Creates *exec if not created yet, on AMF's queue so our submits and AMF
 * calls take the same submit lock, else on a compute queue of @vk->device. */
static gboolean
gst_amf_vk_ensure_compute_operation (GstElement * element,
    GstAmfVkPrivate * vk, GstVulkanOperation ** exec)
{
  GstVulkanQueue *queue;
  GstVulkanCommandPool *pool;
  GError *error = NULL;

  if (*exec)
    return TRUE;

  if (vk->queue)
    queue = (GstVulkanQueue *) gst_object_ref (vk->queue);
  else
    queue = gst_vulkan_device_select_queue (vk->device, VK_QUEUE_COMPUTE_BIT);
  if (!queue)
    return FALSE;

  pool = gst_vulkan_queue_create_command_pool (queue, &error);
  gst_object_unref (queue);
  if (!pool) {
    GST_WARNING_OBJECT (element, "Failed to create command pool: %s",
        error ? error->message : "unknown");
    g_clear_error (&error);
    return FALSE;
  }

  *exec = gst_vulkan_operation_new (pool);
  gst_object_unref (pool);
  return TRUE;
}

/* Adds a barrier for AMF's image to @barriers, to be submitted together
 * with the caller's frame barrier. Queue families are IGNORED since AMF
 * doesn't own them. @extra_src_access is added to the access implied by
 * @old_layout. */
static void
gst_amf_vk_add_amf_image_barrier (GstVulkanOperation * exec,
    GstVulkanBarrierState * barriers, VkImage image, VkImageLayout old_layout,
    VkImageLayout new_layout, VkAccessFlags extra_src_access,
    VkAccessFlags dst_access)
{
#if defined(VK_KHR_synchronization2)
  if (gst_vulkan_operation_use_sync2 (exec)) {
    VkImageMemoryBarrier2KHR barrier = { };

    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2_KHR;
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT_KHR;
    barrier.srcAccessMask = (VkAccessFlags2KHR)
        (gst_amf_vk_src_access_for_layout (old_layout) | extra_src_access);
    barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT_KHR;
    barrier.dstAccessMask = (VkAccessFlags2KHR) dst_access;
    barrier.oldLayout = old_layout;
    barrier.newLayout = new_layout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;

    gst_vulkan_barrier_state_add_raw_barrier (barriers, &barrier,
        VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT_KHR,
        VK_PIPELINE_STAGE_2_TRANSFER_BIT_KHR);
  } else
#endif /* defined(VK_KHR_synchronization2) */
  {
    VkImageMemoryBarrier barrier = { };

    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.srcAccessMask =
        gst_amf_vk_src_access_for_layout (old_layout) | extra_src_access;
    barrier.dstAccessMask = dst_access;
    barrier.oldLayout = old_layout;
    barrier.newLayout = new_layout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = 1;
    barrier.subresourceRange.layerCount = 1;

    gst_vulkan_barrier_state_add_raw_barrier (barriers, &barrier,
        VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
  }
}

/**
 * gst_amf_vk_copy_surface_to_buffer:
 * @element: a #GstElement
 * @vk: a #GstAmfVkPrivate
 * @exec: (inout): a #GstVulkanOperation, created on first use
 * @surface: the AMF output surface
 * @outbuf: the #GstBuffer to copy @surface into
 * @out_info: @outbuf's #GstVideoInfo
 *
 * GPU-copies @surface into @outbuf's VkImage, for when @outbuf couldn't be
 * wrapped by gst_amf_vk_wrap_output_buffer().
 *
 * Returns: %FALSE if the copy isn't possible or fails, the caller then does
 *     a host copy
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_copy_surface_to_buffer (GstElement * element,
    GstAmfVkPrivate * vk, GstVulkanOperation ** exec, AMFSurface * surface,
    GstBuffer * outbuf, const GstVideoInfo * out_info)
{
  GstVulkanDevice *device = vk->device;
  GError *error = NULL;
  AMF_RESULT result;
  GstMemory *mem;
  GstVulkanImageMemory *dst_img;
  AMFVulkanSurface *amf_vk;
  GstVulkanBarrierState *barriers = NULL;
  VkImageLayout dst_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  VkImageLayout src_old_layout;
  VkSemaphore amf_wait_sem = VK_NULL_HANDLE;
  guint n_planes, i;

  if (gst_buffer_n_memory (outbuf) != 1) {
    GST_LOG_OBJECT (element, "Output is not a single Vulkan image; host copy");
    return FALSE;
  }
  mem = gst_buffer_peek_memory (outbuf, 0);
  if (!gst_is_vulkan_image_memory (mem)) {
    GST_LOG_OBJECT (element, "Output is not Vulkan image memory; host copy");
    return FALSE;
  }
  dst_img = (GstVulkanImageMemory *) mem;
  if (dst_img->device != device) {
    GST_LOG_OBJECT (element,
        "Output Vulkan image on a different device; host copy");
    return FALSE;
  }

  if (surface->GetMemoryType () != AMF_MEMORY_VULKAN) {
    gst_amf_vk_lock (vk);
    result = surface->Convert (AMF_MEMORY_VULKAN);
    gst_amf_vk_unlock (vk);

    if (result != AMF_OK) {
      GST_WARNING_OBJECT (element,
          "AMF surface Convert(VULKAN) failed; host copy");
      return FALSE;
    }
  }

  amf_vk = gst_amf_vk_get_valid_surface_desc (surface);
  if (!amf_vk) {
    GST_WARNING_OBJECT (element,
        "AMF output surface has no usable VkImage; host copy");
    return FALSE;
  }
  src_old_layout = (VkImageLayout) amf_vk->eCurrentLayout;
  if (src_old_layout == VK_IMAGE_LAYOUT_UNDEFINED) {
    /* Leaving UNDEFINED may discard the contents. */
    GST_WARNING_OBJECT (element,
        "AMF output surface reports UNDEFINED layout; host copy");
    return FALSE;
  }

  /* AMF signals hSemaphore when bSubmitted is set. A chained timeline
   * semaphore needs a wait value we can't pass to
   * gst_vulkan_operation_add_wait_semaphore(), so bail out then. */
  if (amf_vk->Sync.hSemaphore != VK_NULL_HANDLE) {
    AMFVulkanTimeline *timeline = (AMFVulkanTimeline *) amf_vk->Sync.pNext;

    while (timeline
        && timeline->eExtensionType != AMF_VARIANT_TIMELINE_SEMAPHORE)
      timeline = (AMFVulkanTimeline *) timeline->pNext;

    if (timeline) {
      GST_WARNING_OBJECT (element,
          "AMF output surface uses a Vulkan timeline semaphore; host copy");
      return FALSE;
    }

    if (amf_vk->Sync.bSubmitted) {
      /* Cleared only after the submit below succeeds, so an aborted
       * attempt still reads as pending. */
      amf_wait_sem = amf_vk->Sync.hSemaphore;
    }
  }

  n_planes = GST_VIDEO_INFO_N_PLANES (out_info);

  if (!gst_amf_vk_ensure_compute_operation (element, vk, exec)) {
    GST_WARNING_OBJECT (element,
        "Failed to set up the output copy operation; host copy");
    return FALSE;
  }

  if (!gst_vulkan_operation_add_dependency_frame (*exec, outbuf,
          VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT))
    goto reset_fail;

  if (!gst_vulkan_operation_begin (*exec, &error)) {
    GST_WARNING_OBJECT (element, "operation_begin failed: %s",
        error ? error->message : "unknown");
    g_clear_error (&error);
    goto reset_fail;
  }

  /* AMF owns the semaphore. Wait at TOP_OF_PIPE so the barrier below is
   * also blocked, as in AMF's TransitionSurface sample. */
  if (amf_wait_sem != VK_NULL_HANDLE) {
    GstVulkanHandle *sem_handle = gst_vulkan_handle_new_wrapped (device,
        GST_VULKAN_HANDLE_TYPE_SEMAPHORE,
        (GstVulkanHandleTypedef) amf_wait_sem, NULL, NULL);
    /* transfer full */
    gst_vulkan_operation_add_wait_semaphore (*exec, sem_handle,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT);
  }

  /* Submitted together with the barrier for AMF's image below. */
  if (!gst_vulkan_operation_add_frame_barrier (*exec, outbuf,
          VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
          VK_ACCESS_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          NULL))
    goto reset_fail;

  barriers = gst_vulkan_operation_get_barriers (*exec);
  if (!barriers)
    goto reset_fail;

  gst_amf_vk_add_amf_image_barrier (*exec, barriers, amf_vk->hImage,
      src_old_layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
      VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_TRANSFER_READ_BIT);

  /* Submits both barriers. */
  gst_vulkan_barrier_state_pipeline_barrier (barriers, (*exec)->cmd_buf, 0);

  for (i = 0; i < n_planes; i++) {
    VkImageAspectFlags aspect = (n_planes == 1) ? VK_IMAGE_ASPECT_COLOR_BIT
        : (VkImageAspectFlags) (VK_IMAGE_ASPECT_PLANE_0_BIT << i);
    VkImageCopy region = { };

    region.srcSubresource.aspectMask = aspect;
    region.srcSubresource.layerCount = 1;
    region.dstSubresource.aspectMask = aspect;
    region.dstSubresource.layerCount = 1;
    region.extent.width = GST_VIDEO_INFO_COMP_WIDTH (out_info, i);
    region.extent.height = GST_VIDEO_INFO_COMP_HEIGHT (out_info, i);
    region.extent.depth = 1;

    gst_vulkan_command_buffer_lock ((*exec)->cmd_buf);
    vkCmdCopyImage ((*exec)->cmd_buf->cmd, amf_vk->hImage,
        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst_img->image, dst_layout, 1,
        &region);
    gst_vulkan_command_buffer_unlock ((*exec)->cmd_buf);
  }

  if (!gst_vulkan_operation_end (*exec, &error)) {
    GST_WARNING_OBJECT (element, "operation_end failed: %s",
        error ? error->message : "unknown");
    g_clear_error (&error);
    goto reset_fail;
  }

  /* Our submit consumed the semaphore. Waiting on it again would hang. */
  if (amf_wait_sem != VK_NULL_HANDLE)
    amf_vk->Sync.bSubmitted = false;

  if (dst_img->timeline_semaphore) {
    /* Our submit signals outbuf's timeline semaphore, so downstream waits
     * GPU-side; only keep @surface alive until the copy has read it. */
    GstVulkanTrashList *trash_list =
        gst_vulkan_operation_get_trash_list (*exec);
    GstVulkanFence *fence = gst_vulkan_operation_get_last_fence (*exec);

    surface->Acquire ();
    gst_vulkan_trash_list_add (trash_list,
        gst_vulkan_trash_list_acquire (trash_list, fence,
            gst_amf_vk_release_surface, surface));
    gst_vulkan_fence_unref (fence);
  } else if (!gst_vulkan_operation_wait (*exec)) {
    /* Nothing for downstream to wait on: block. Only logged, like
     * vulkandownload does. */
    GST_WARNING_OBJECT (element, "waiting for the output copy failed");
  }

  /* Report back the layout we left AMF's image in. */
  amf_vk->eCurrentLayout = (amf_uint32) VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

  return TRUE;

reset_fail:
  gst_vulkan_operation_reset (*exec);
  return FALSE;
}

/* Set as qdata on a shared input image by the tee branch that moved it to
 * TRANSFER_SRC_OPTIMAL. Other branches wait on its fence. */
typedef struct
{
  GstVulkanFence *fence;
} GstAmfVkSharedTransition;

static void
gst_amf_vk_shared_transition_free (gpointer data)
{
  GstAmfVkSharedTransition *shared = (GstAmfVkSharedTransition *) data;

  gst_vulkan_fence_unref (shared->fence);
  g_free (shared);
}

/* Retries when a sibling branch changed the shared image's barrier state. */
#define GST_AMF_VK_GPU_COPY_MAX_ATTEMPTS 3

/**
 * gst_amf_vk_create_surface_via_gpu_copy:
 * @element: a #GstElement
 * @context: an AMF context
 * @vk: a #GstAmfVkPrivate
 * @inbuf: a Vulkan image #GstBuffer on @vk's device that
 *     gst_amf_vk_buffer_is_importable() rejected
 * @in_info: @inbuf's #GstVideoInfo
 * @amf_fmt: the AMF surface format to allocate
 * @out_surface: (out) (transfer full) (nullable): the resulting AMF surface
 *
 * GPU-copies @inbuf into a surface allocated by AMF. Typical case is a tee
 * feeding one frame to several AMF elements. Only one branch transitions the
 * shared image and publishes its fence as qdata, the others wait on it.
 *
 * Returns: an AMF result code
 *
 * Since: 1.30
 */
AMF_RESULT
gst_amf_vk_create_surface_via_gpu_copy (GstElement * element,
    AMFContext * context, GstAmfVkPrivate * vk, GstBuffer * inbuf,
    const GstVideoInfo * in_info, AMF_SURFACE_FORMAT amf_fmt,
    AMFSurface ** out_surface)
{
  GError *error = NULL;
  guint n_src_mem, n_planes, i;
  AMFSurfacePtr amf_surface;
  AMFVulkanSurface *amf_vk;
  GstVulkanBarrierState *barriers = NULL;
  VkImageLayout dst_old_layout;
  AMF_RESULT result;

  *out_surface = nullptr;

  if (!vk->amf_device || !vk->device || amf_fmt == AMF_SURFACE_UNKNOWN)
    return AMF_NOT_SUPPORTED;

  n_src_mem = gst_buffer_n_memory (inbuf);
  n_planes = GST_VIDEO_INFO_N_PLANES (in_info);
  if (n_src_mem != 1 && n_src_mem != n_planes)
    return AMF_INVALID_ARG;

  /* All planes must be Vulkan images on our device. */
  for (i = 0; i < n_planes; i++) {
    GstMemory *smem = gst_buffer_peek_memory (inbuf, n_src_mem == 1 ? 0 : i);

    if (!smem || !gst_is_vulkan_image_memory (smem)
        || ((GstVulkanImageMemory *) smem)->device != vk->device)
      return AMF_INVALID_ARG;
  }

  gst_amf_vk_lock (vk);
  result = context->AllocSurface (AMF_MEMORY_VULKAN, amf_fmt,
      GST_VIDEO_INFO_WIDTH (in_info), GST_VIDEO_INFO_HEIGHT (in_info),
      &amf_surface);
  gst_amf_vk_unlock (vk);
  if (result != AMF_OK) {
    GST_WARNING_OBJECT (element, "AllocSurface failed, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    return result;
  }

  amf_vk = gst_amf_vk_get_valid_surface_desc (amf_surface.GetPtr ());
  if (!amf_vk) {
    GST_WARNING_OBJECT (element,
        "AMF input surface has no usable VkImage after Convert(VULKAN)");
    return AMF_FAIL;
  }
  /* UNDEFINED is fine here, every pixel gets overwritten. */
  dst_old_layout = (VkImageLayout) amf_vk->eCurrentLayout;

  if (!gst_amf_vk_ensure_compute_operation (element, vk, &vk->input_exec)) {
    GST_WARNING_OBJECT (element, "Failed to set up the input copy operation");
    return AMF_FAIL;
  }

  {
    GQuark shared_transition_quark =
        g_quark_from_static_string ("gst-amf-vk-shared-transition");
    GstMemory *primary_smem = gst_buffer_peek_memory (inbuf, 0);
    GstVulkanImageMemory *primary_simg = (GstVulkanImageMemory *) primary_smem;

    for (guint attempt = 0; attempt < GST_AMF_VK_GPU_COPY_MAX_ATTEMPTS;
        attempt++) {
      gboolean is_last_attempt =
          attempt + 1 >= GST_AMF_VK_GPU_COPY_MAX_ATTEMPTS;
      GstVulkanFence *follow_fence = NULL;

      gst_vulkan_image_memory_lock (primary_simg);
      {
        GstVulkanBarrierImageInfo cur_info = { };

        gst_vulkan_image_memory_peek_barrier_unlocked (primary_simg, &cur_info);
        if (cur_info.image_layout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
          GstAmfVkSharedTransition *shared = (GstAmfVkSharedTransition *)
              gst_mini_object_get_qdata (GST_MINI_OBJECT_CAST (primary_simg),
              shared_transition_quark);

          if (shared)
            follow_fence = gst_vulkan_fence_ref (shared->fence);
        }
        gst_vulkan_barrier_image_info_clear (&cur_info);
      }
      gst_vulkan_image_memory_unlock (primary_simg);

      if (follow_fence) {
        /* Another branch already transitioned the image. Wait for it and only
         * copy. */
        VkFence raw_fence = GST_VULKAN_FENCE_FENCE (follow_fence);

        vkWaitForFences (vk->device->device, 1, &raw_fence, VK_TRUE,
            GST_AMF_VK_SYNC_WAIT_TIMEOUT_NS);
        gst_vulkan_fence_unref (follow_fence);
        GST_TRACE_OBJECT (element, "Input copy: following a sibling tee "
            "branch's already-transitioned shared buffer");
      }

      if (!gst_vulkan_operation_add_dependency_frame (vk->input_exec, inbuf,
              VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
              VK_PIPELINE_STAGE_TRANSFER_BIT)) {
        if (!is_last_attempt) {
          /* Drop the dependencies already added for this attempt. */
          gst_vulkan_operation_reset (vk->input_exec);
          continue;
        }
        GST_WARNING_OBJECT (element, "add_dependency_frame failed");
        goto reset_fail;
      }

      if (!gst_vulkan_operation_begin (vk->input_exec, &error)) {
        GST_WARNING_OBJECT (element, "operation_begin failed: %s",
            error ? error->message : "unknown");
        g_clear_error (&error);
        goto reset_fail;
      }

      /* Not needed when following another branch, the image is already in
       * TRANSFER_SRC_OPTIMAL. */
      if (!follow_fence) {
        if (!gst_vulkan_operation_add_frame_barrier (vk->input_exec, inbuf,
                VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, NULL)) {
          if (!is_last_attempt) {
            gst_vulkan_operation_reset (vk->input_exec);
            continue;
          }
          GST_WARNING_OBJECT (element, "add_frame_barrier failed");
          goto reset_fail;
        }
      }

      barriers = gst_vulkan_operation_get_barriers (vk->input_exec);
      if (!barriers)
        goto reset_fail;

      /* No extra source access, the contents are overwritten. */
      gst_amf_vk_add_amf_image_barrier (vk->input_exec, barriers,
          amf_vk->hImage, dst_old_layout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
          0, VK_ACCESS_TRANSFER_WRITE_BIT);

      /* Submits both barriers. */
      gst_vulkan_barrier_state_pipeline_barrier (barriers,
          vk->input_exec->cmd_buf, 0);

      for (i = 0; i < n_planes; i++) {
        GstMemory *smem =
            gst_buffer_peek_memory (inbuf, n_src_mem == 1 ? 0 : i);
        GstVulkanImageMemory *simg = (GstVulkanImageMemory *) smem;
        /* One multi-planar image uses a plane aspect per plane, one image per
         * plane uses COLOR. */
        VkImageAspectFlags src_aspect = (n_src_mem == 1)
            ? ((n_planes == 1) ? VK_IMAGE_ASPECT_COLOR_BIT
            : (VkImageAspectFlags) (VK_IMAGE_ASPECT_PLANE_0_BIT << i))
            : VK_IMAGE_ASPECT_COLOR_BIT;
        VkImageAspectFlags dst_aspect = (n_planes == 1)
            ? VK_IMAGE_ASPECT_COLOR_BIT
            : (VkImageAspectFlags) (VK_IMAGE_ASPECT_PLANE_0_BIT << i);
        VkImageCopy region = { };

        region.srcSubresource.aspectMask = src_aspect;
        region.srcSubresource.layerCount = 1;
        region.dstSubresource.aspectMask = dst_aspect;
        region.dstSubresource.layerCount = 1;
        region.extent.width = GST_VIDEO_INFO_COMP_WIDTH (in_info, i);
        region.extent.height = GST_VIDEO_INFO_COMP_HEIGHT (in_info, i);
        region.extent.depth = 1;

        gst_vulkan_command_buffer_lock (vk->input_exec->cmd_buf);
        vkCmdCopyImage (vk->input_exec->cmd_buf->cmd, simg->image,
            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, amf_vk->hImage,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        gst_vulkan_command_buffer_unlock (vk->input_exec->cmd_buf);
      }

      if (gst_vulkan_operation_end (vk->input_exec, &error)) {
        if (!follow_fence) {
          /* Publish our fence for other branches. If one already published, keep
           * it, both fences mean the same transition. */
          GstVulkanFence *our_fence =
              gst_vulkan_operation_get_last_fence (vk->input_exec);

          if (our_fence) {
            gst_vulkan_image_memory_lock (primary_simg);
            if (!gst_mini_object_get_qdata (GST_MINI_OBJECT_CAST
                    (primary_simg), shared_transition_quark)) {
              GstAmfVkSharedTransition *shared =
                  g_new (GstAmfVkSharedTransition, 1);

              shared->fence = our_fence;
              gst_mini_object_set_qdata (GST_MINI_OBJECT_CAST (primary_simg),
                  shared_transition_quark, shared,
                  gst_amf_vk_shared_transition_free);
            } else {
              gst_vulkan_fence_unref (our_fence);
            }
            gst_vulkan_image_memory_unlock (primary_simg);
          }
        }
        break;
      }

      if (g_error_matches (error, GST_VULKAN_ERROR, VK_ERROR_OUT_OF_DATE_KHR)
          && !is_last_attempt) {
        GST_DEBUG_OBJECT (element, "Input copy barrier went stale (attempt "
            "%u/%u), a sibling tee branch committed its own transition to "
            "this shared buffer first -- retrying", attempt + 1,
            GST_AMF_VK_GPU_COPY_MAX_ATTEMPTS);
        g_clear_error (&error);
        continue;
      }

      GST_WARNING_OBJECT (element, "operation_end failed: %s",
          error ? error->message : "unknown");
      g_clear_error (&error);
      goto reset_fail;
    }
  }

  /* AMF won't wait on anything for this surface, so block until the copy is
   * done. Only logged on failure, like vulkandownload. */
  if (!gst_vulkan_operation_wait (vk->input_exec))
    GST_WARNING_OBJECT (element, "waiting for the input copy failed");

  /* Report back the layout we left AMF's image in. */
  amf_vk->eCurrentLayout = (amf_uint32) VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

  GST_TRACE_OBJECT (element, "Input path: vulkan-gpu-copy");
  *out_surface = amf_surface.Detach ();
  return AMF_OK;

reset_fail:
  gst_vulkan_operation_reset (vk->input_exec);
  return AMF_FAIL;
}

/**
 * gst_amf_vk_create_input_surface:
 * @element: a #GstElement
 * @context: an AMF context
 * @vk: a #GstAmfVkPrivate
 * @api: the active #GstAmfApi
 * @info: @inbuf's #GstVideoInfo
 * @amf_fmt: the AMF surface format @inbuf holds
 * @inbuf: a #GstBuffer
 * @surface: (out) (transfer full): the resulting AMF surface
 *
 * Imports @inbuf's VkImage directly if possible, otherwise GPU-copies it into
 * an AMF surface. Fails if @api isn't Vulkan, @inbuf isn't a Vulkan image or
 * both ways fail, the caller then uses the host path.
 *
 * Returns: an AMF result code
 *
 * Since: 1.30
 */
AMF_RESULT
gst_amf_vk_create_input_surface (GstElement * element, AMFContext * context,
    GstAmfVkPrivate * vk, GstAmfApi api, const GstVideoInfo * info,
    AMF_SURFACE_FORMAT amf_fmt, GstBuffer * inbuf, AMFSurface ** surface)
{
  GstMemory *mem = gst_buffer_peek_memory (inbuf, 0);
  AMF_RESULT result;

  if (api != GST_AMF_API_VULKAN || !mem || !gst_is_vulkan_image_memory (mem))
    return AMF_NOT_SUPPORTED;

  if (gst_amf_vk_buffer_is_importable (element, inbuf, vk, amf_fmt)) {
    result = gst_amf_vk_create_surface (element, context, vk, inbuf, surface);
    if (result == AMF_OK)
      return AMF_OK;

    GST_WARNING_OBJECT (element, "Vulkan native import failed, result %"
        GST_AMF_RESULT_FORMAT ", trying GPU copy",
        GST_AMF_RESULT_ARGS (result));
  }

  result = gst_amf_vk_create_surface_via_gpu_copy (element, context, vk,
      inbuf, info, amf_fmt, surface);
  if (result != AMF_OK) {
    GST_LOG_OBJECT (element, "Vulkan GPU-copy fallback failed, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
  }

  return result;
}

/**
 * gst_amf_vk_wrap_output_buffer:
 * @element: a #GstElement
 * @context: an AMF context
 * @outbuf: the #GstBuffer AMF should write into
 * @vk: a #GstAmfVkPrivate
 * @expected_format: the AMF surface format @outbuf must match
 * @width: @outbuf's width
 * @height: @outbuf's height
 * @desc: (out caller-allocates): @outbuf's image descriptor. AMF keeps the
 *     pointer, so it must outlive @surface
 * @timeline: (out) (nullable): @outbuf's timeline semaphore and value, when
 *     timeline semaphores are used. AMF updates uiCount in place, see
 *     gst_amf_vk_wait_surface_written()
 * @observer: the release callback for @surface
 * @surface: (out) (transfer full) (nullable): the resulting AMF surface
 * @wrapped_image: (out) (nullable): @outbuf's VkImage
 *
 * Wraps @outbuf's VkImage as an AMF output surface.
 *
 * Returns: %FALSE, with @surface unset, if @outbuf can't be imported
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_wrap_output_buffer (GstElement * element, AMFContext * context,
    GstBuffer * outbuf, GstAmfVkPrivate * vk,
    AMF_SURFACE_FORMAT expected_format, guint width, guint height,
    AMFVulkanSurface * desc, AMFVulkanTimeline * timeline,
    AMFSurfaceObserver * observer, AMFSurface ** surface,
    VkImage * wrapped_image)
{
  GstMemory *mem;
  GstVulkanImageMemory *vk_mem;
  AMF_RESULT result;

  *wrapped_image = VK_NULL_HANDLE;
  *surface = nullptr;

  if (!context || !outbuf || expected_format == AMF_SURFACE_UNKNOWN)
    return FALSE;

  if (!gst_amf_vk_buffer_is_importable (element, outbuf, vk, expected_format))
    return FALSE;

  mem = gst_buffer_peek_memory (outbuf, 0);
  vk_mem = (GstVulkanImageMemory *) mem;

  if (width != vk_mem->create_info.extent.width
      || height != vk_mem->create_info.extent.height)
    return FALSE;

  gst_amf_vk_fill_surface_desc (vk_mem, desc);

  if (vk->use_timeline_semaphores && vk_mem->timeline_semaphore) {
    guint64 current_value;

    if (!timeline) {
      GST_ERROR_OBJECT (element,
          "Flag 'use_timeline_semaphores' is set to TRUE, but 'timeline' is "
          "not provided.");
      return FALSE;
    }

    gst_vulkan_timeline_semaphore_lock (vk_mem->timeline_semaphore);
    current_value = gst_vulkan_timeline_semaphore_peek_unlocked
        (vk_mem->timeline_semaphore);
    gst_vulkan_timeline_semaphore_unlock (vk_mem->timeline_semaphore);

    timeline->cbSizeof = sizeof (*timeline);
    timeline->eExtensionType = AMF_VARIANT_TIMELINE_SEMAPHORE;
    timeline->pNext = nullptr;
    timeline->uiCount = current_value;

    desc->Sync.hSemaphore =
        (VkSemaphore) vk_mem->timeline_semaphore->semaphore->handle;
    desc->Sync.pNext = timeline;
  }

  result = AMFContext1Ptr (context)->CreateSurfaceFromVulkanNative (desc,
      surface, observer);
  if (result != AMF_OK || !*surface) {
    GST_LOG_OBJECT (element,
        "CreateSurfaceFromVulkanNative for output failed (%"
        GST_AMF_RESULT_FORMAT "), using AMF allocator",
        GST_AMF_RESULT_ARGS (result));
    *surface = nullptr;
    return FALSE;
  }

  *wrapped_image = vk_mem->image;
  GST_LOG_OBJECT (element,
      "AMF output surface wrapped from downstream Vulkan image (%ux%u)",
      width, height);
  return TRUE;
}

/**
 * gst_amf_vk_surface_wraps_image:
 * @surface: an AMF surface
 * @image: a `VkImage` handle
 *
 * Returns: %TRUE if @surface's native Vulkan descriptor references @image
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_surface_wraps_image (AMFSurface * surface, VkImage image)
{
  AMFVulkanSurface *amf_vk;

  if (!surface || image == VK_NULL_HANDLE)
    return FALSE;

  amf_vk = gst_amf_vk_surface_get_native_desc (surface);
  return amf_vk && amf_vk->hImage == image;
}

/**
 * gst_amf_vk_wait_surface_written:
 * @element: a #GstElement
 * @vk: a #GstAmfVkPrivate
 * @outbuf: the #GstBuffer @surface wraps
 * @surface: the surface AMF just wrote
 * @timeline: (nullable): the timeline passed to
 *     gst_amf_vk_wrap_output_buffer() for @surface
 *
 * With @timeline, sets the value AMF signalled on @outbuf's timeline
 * semaphore, so downstream waits for AMF. Otherwise host-waits on AMF's
 * Sync.hFence.
 *
 * Returns: %FALSE if there is no fence to wait on or the wait fails
 *
 * Since: 1.30
 */
gboolean
gst_amf_vk_wait_surface_written (GstElement * element, GstAmfVkPrivate * vk,
    GstBuffer * outbuf, AMFSurface * surface,
    const AMFVulkanTimeline * timeline)
{
  AMFVulkanSurface *amf_vk;
  GstMemory *mem;
  GstVulkanImageMemory *vk_mem;
  VkFence fence;
  VkResult vkres;

  if (!surface)
    return TRUE;

  mem = gst_buffer_peek_memory (outbuf, 0);
  vk_mem = gst_is_vulkan_image_memory (mem) ?
      (GstVulkanImageMemory *) mem : nullptr;
  if (vk->use_timeline_semaphores && vk_mem && vk_mem->timeline_semaphore) {
    guint64 old_value;

    if (!timeline) {
      GST_ERROR_OBJECT (element,
          "Flag 'use_timeline_semaphores' is set to TRUE, but 'timeline' is "
          "not provided.");
      return FALSE;
    }

    gst_vulkan_timeline_semaphore_lock (vk_mem->timeline_semaphore);
    old_value = gst_vulkan_timeline_semaphore_peek_unlocked
        (vk_mem->timeline_semaphore);
    gst_vulkan_timeline_semaphore_compare_exchange_unlocked
        (vk_mem->timeline_semaphore, old_value, timeline->uiCount);
    gst_vulkan_timeline_semaphore_unlock (vk_mem->timeline_semaphore);

    return TRUE;
  }

  amf_vk = gst_amf_vk_surface_get_native_desc (surface);
  if (!amf_vk)
    return TRUE;

  /* AMF wrote on its own queue and we have no command buffer here, so wait
   * on the host. */
  if (amf_vk->Sync.hFence == VK_NULL_HANDLE) {
    GST_WARNING_OBJECT (element,
        "AMF gave no completion fence for its Vulkan zero-copy output; "
        "host copy");
    return FALSE;
  }

  fence = (VkFence) amf_vk->Sync.hFence;
  vkres = vkWaitForFences (vk->device->device, 1, &fence, VK_TRUE,
      GST_AMF_VK_SYNC_WAIT_TIMEOUT_NS);
  /* AMF owns the fence, just clear it. */
  amf_vk->Sync.hFence = VK_NULL_HANDLE;
  if (vkres != VK_SUCCESS) {
    GST_WARNING_OBJECT (element,
        "vkWaitForFences on AMF's output fence failed or timed out "
        "(result %d); host copy", (int) vkres);
    return FALSE;
  }

  return TRUE;
}

/**
 * gst_amf_vk_adopt_surface_barrier:
 * @element: a #GstElement
 * @outbuf: the #GstBuffer @surface wraps
 * @surface: the surface AMF just wrote
 *
 * Updates @outbuf's tracked barrier state to the layout and access AMF left,
 * so the next user emits a correct barrier. Call after
 * gst_amf_vk_wait_surface_written().
 *
 * Since: 1.30
 */
void
gst_amf_vk_adopt_surface_barrier (GstElement * element, GstBuffer * outbuf,
    AMFSurface * surface)
{
  AMFVulkanSurface *amf_vk = gst_amf_vk_surface_get_native_desc (surface);
  VkImageLayout layout;
  guint i, n_mem;

  if (!amf_vk)
    return;

  layout = (VkImageLayout) amf_vk->eCurrentLayout;
  if (layout == VK_IMAGE_LAYOUT_UNDEFINED)
    return;

  n_mem = gst_buffer_n_memory (outbuf);
  for (i = 0; i < n_mem; i++) {
    GstMemory *mem = gst_buffer_peek_memory (outbuf, i);
    GstVulkanImageMemory *vk_mem;
    GstVulkanBarrierImageInfo old_info = { }, new_info = { };

    if (!gst_is_vulkan_image_memory (mem))
      continue;
    vk_mem = (GstVulkanImageMemory *) mem;

    gst_vulkan_image_memory_lock (vk_mem);
    gst_vulkan_image_memory_peek_barrier_unlocked (vk_mem, &old_info);
    new_info = old_info;
    /* not an owned ref: cleared via old_info below, never via new_info */
    new_info.parent.queue = NULL;
    new_info.parent.pipeline_stages = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    new_info.parent.access_flags = VK_ACCESS_SHADER_WRITE_BIT;
    new_info.image_layout = layout;
    gst_vulkan_image_memory_compare_exchange_barrier_unlocked (vk_mem,
        &old_info, &new_info);
    gst_vulkan_image_memory_unlock (vk_mem);
    /* Drop the ref gst_vulkan_image_memory_peek_barrier_unlocked() took. */
    gst_vulkan_barrier_memory_info_clear (&old_info.parent);
  }

  GST_LOG_OBJECT (element, "adopted AMF output layout %d into %u memory(ies)",
      (gint) layout, n_mem);
}

/**
 * gst_amf_vk_get_memory_caps:
 * @caps: a #GstCaps
 * @comp: an AMF component
 *
 * Doesn't modify @caps.
 *
 * Returns: (transfer full) (nullable): a memory:VulkanImage copy of @caps,
 *     or %NULL if @comp has no Vulkan device or the AMF runtime is too old
 *     for zero-copy
 *
 * Since: 1.30
 */
GstCaps *
gst_amf_vk_get_memory_caps (GstCaps * caps, AMFComponent * comp)
{
  AMFContext2Ptr ctx (comp->GetContext ());
  GstCaps *vk_caps;

  if (gst_amf_get_version () < GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION)
    return nullptr;

  if (!ctx || !ctx->GetVulkanDevice ())
    return nullptr;

  vk_caps = gst_caps_copy (caps);
  for (guint i = 0; i < gst_caps_get_size (vk_caps); i++) {
    gst_caps_set_features (vk_caps, i,
        gst_caps_features_new (GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE, NULL));
  }

  return vk_caps;
}

#endif /* HAVE_GST_VULKAN */

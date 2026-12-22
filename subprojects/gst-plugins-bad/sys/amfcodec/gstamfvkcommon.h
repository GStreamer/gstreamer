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

#pragma once

#ifdef HAVE_GST_VULKAN

#include <gst/gst.h>
#include <gst/video/video.h>
#include <gst/vulkan/vulkan.h>
#include <core/Context.h>
#include <core/Surface.h>
#include <core/VulkanAMF.h>
#include <components/Component.h>
#include "gstamfutils.h"
#include <mutex>
#include <vector>

#ifdef __cplusplus
using namespace amf;

class GstAmfVkInputSurfaceHolder;
#endif

G_BEGIN_DECLS

/* Vulkan/AMF interop helpers shared by GstAmfEncoder and GstAmfBaseFilter. */

/* First AMF runtime that imports an externally created Vulkan device; the
 * minimum differs per platform. */
#ifdef G_OS_WIN32
#define GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION \
    AMF_MAKE_FULL_VERSION (1, 5, 2, 0)
#else
#define GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION \
    AMF_MAKE_FULL_VERSION (1, 5, 3, 0)
#endif

/* printf helpers for an AMF full version */
#define GST_AMF_VERSION_FORMAT "%u.%u.%u"
#define GST_AMF_VERSION_ARGS(v) \
    (guint) AMF_GET_MAJOR_VERSION (v), (guint) AMF_GET_MINOR_VERSION (v), \
    (guint) AMF_GET_SUBMINOR_VERSION (v)

/* @amf_device is set only when AMF imported our VkDevice (new enough
 * runtime and a compute queue); it enables the zero-copy paths. */
typedef struct _GstAmfVkPrivate
{
  /* Set by the subclass before gst_amf_vk_open_context(). */
  guint device_index = 0;

  GstVulkanInstance *instance;
  GstVulkanDevice *device;
  AMFVulkanDevice *amf_device;
  /* Queue AMF submits to, shared with GStreamer. Set with amf_device. */
  GstVulkanQueue *queue;

  /* AMF accepted AMF_CONTEXT_VULKAN_USE_TIMELINE_SEMAPHORES, so we pass it our
   * timeline semaphores instead of waiting on the host. */
  gboolean use_timeline_semaphores;

  /* Used by gst_amf_vk_create_surface_via_gpu_copy(). */
  GstVulkanOperation *input_exec;

  /* Input surfaces AMF released, synced back in
   * gst_amf_vk_sync_back_released(). AMF may release them while the queue
   * submit lock is held, where taking memory locks would invert the lock
   * order. released_lock is taken last. */
  std::mutex released_lock;
  std::vector < GstAmfVkInputSurfaceHolder * >released;
} GstAmfVkPrivate;

void gst_amf_vk_attach_requested_extensions_context (GstElement * element);

void gst_amf_vk_private_init (GstAmfVkPrivate * vk);

gboolean gst_amf_vk_open_context (GstAmfVkPrivate * vk, GstElement * element,
    AMFContext * context);

void gst_amf_vk_private_clear (GstAmfVkPrivate * vk);

void gst_amf_vk_lock (GstAmfVkPrivate * vk);

void gst_amf_vk_unlock (GstAmfVkPrivate * vk);

void gst_amf_vk_sync_back_released (GstAmfVkPrivate * vk);

void gst_amf_vk_set_context (GstElement * element, GstContext * context,
    GstAmfVkPrivate * vk);

gboolean gst_amf_vk_handle_context_query (GstElement * element,
    GstQuery * query, GstPadDirection direction, GstAmfVkPrivate * vk);

gboolean gst_amf_vk_buffer_is_importable (GstElement * element,
    GstBuffer * buffer, GstAmfVkPrivate * vk, AMF_SURFACE_FORMAT amf_fmt);

AMF_RESULT gst_amf_vk_create_surface (GstElement * element,
    AMFContext * context, GstAmfVkPrivate * vk, GstBuffer * buffer,
    AMFSurface ** surface);

AMF_RESULT gst_amf_vk_create_surface_via_gpu_copy (GstElement * element,
    AMFContext * context, GstAmfVkPrivate * vk, GstBuffer * inbuf,
    const GstVideoInfo * in_info, AMF_SURFACE_FORMAT amf_fmt,
    AMFSurface ** out_surface);

AMF_RESULT gst_amf_vk_create_input_surface (GstElement * element,
    AMFContext * context, GstAmfVkPrivate * vk, GstAmfApi api,
    const GstVideoInfo * info, AMF_SURFACE_FORMAT amf_fmt, GstBuffer * inbuf,
    AMFSurface ** surface);

GstBufferPool *gst_amf_vk_new_pool (GstVulkanDevice * device, GstCaps * caps,
    const GstVideoInfo * info);

gboolean gst_amf_vk_copy_surface_to_buffer (GstElement * element,
    GstAmfVkPrivate * vk, GstVulkanOperation ** exec,
    AMFSurface * surface, GstBuffer * outbuf, const GstVideoInfo * out_info);

gboolean gst_amf_vk_wrap_output_buffer (GstElement * element,
    AMFContext * context, GstBuffer * outbuf, GstAmfVkPrivate * vk,
    AMF_SURFACE_FORMAT expected_format, guint width, guint height,
    AMFVulkanSurface * desc, AMFVulkanTimeline * timeline,
    AMFSurfaceObserver * observer, AMFSurface ** surface,
    VkImage * wrapped_image);

gboolean gst_amf_vk_surface_wraps_image (AMFSurface * surface,
    VkImage image);

gboolean gst_amf_vk_wait_surface_written (GstElement * element,
    GstAmfVkPrivate * vk, GstBuffer * outbuf, AMFSurface * surface,
    const AMFVulkanTimeline * timeline);

void gst_amf_vk_adopt_surface_barrier (GstElement * element, GstBuffer * outbuf,
    AMFSurface * surface);

GstCaps * gst_amf_vk_get_memory_caps (GstCaps * caps, AMFComponent * comp);

G_END_DECLS

#endif /* HAVE_GST_VULKAN */

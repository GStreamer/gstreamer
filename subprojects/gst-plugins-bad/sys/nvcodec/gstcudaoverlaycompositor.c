/* GStreamer
 * Copyright (C) 2026 Nirbheek Chauhan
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

/**
 * SECTION:element-cudaoverlaycompositor
 * @title: cudaoverlaycompositor
 * @short_description: Blends GstVideoOverlayCompositionMeta onto CUDA video frames
 *
 * `cudaoverlaycompositor` blends upstream `GstVideoOverlayCompositionMeta` rectangles
 * directly onto `memory:CUDAMemory` video frames on the GPU using CUDA.
 *
 * When the input CUDA buffer is writable, blending is performed in-place
 * without copying the video frame. Shared or read-only input buffers fall back
 * to a device-to-device copy into a pooled CUDA buffer.
 *
 * ## Example launch line
 * ```
 * gst-launch-1.0 videotestsrc ! video/x-raw,format=NV12 ! cudaupload ! \
 *     textoverlay text="Hello CUDA" ! cudaoverlaycompositor ! cudadownload ! autovideosink
 * ```
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>

#include "gstcudaoverlaycompositor.h"

GST_DEBUG_CATEGORY_STATIC (gst_cuda_overlay_compositor_debug);
#define GST_CAT_DEFAULT gst_cuda_overlay_compositor_debug

#define MAX_UNUSED_OVERLAY_BUFS 8

#define GST_CUDA_OVERLAY_COMPOSITOR_FORMATS \
    "{ I420, YV12, NV12, NV21, P010_10LE, P012_LE, P016_LE, I420_10LE, " \
    "I420_12LE, Y444, Y444_10LE, Y444_12LE, Y444_16LE, BGRA, RGBA, RGBx, " \
    "BGRx, ARGB, ABGR, RGB, BGR, BGR10A2_LE, RGB10A2_LE, Y42B, I422_10LE, " \
    "I422_12LE, RGBP, BGRP, GBR, GBRA, GBR_10LE, GBR_12LE, GBR_16LE, VUYA }"

static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE ("sink",
    GST_PAD_SINK,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS (GST_VIDEO_CAPS_MAKE_WITH_FEATURES
        (GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY ","
            GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION,
            GST_CUDA_OVERLAY_COMPOSITOR_FORMATS) "; "
        GST_VIDEO_CAPS_MAKE_WITH_FEATURES (GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY,
            GST_CUDA_OVERLAY_COMPOSITOR_FORMATS)));

static GstStaticPadTemplate src_template = GST_STATIC_PAD_TEMPLATE ("src",
    GST_PAD_SRC,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS (GST_VIDEO_CAPS_MAKE_WITH_FEATURES
        (GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY ","
            GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION,
            GST_CUDA_OVERLAY_COMPOSITOR_FORMATS) "; "
        GST_VIDEO_CAPS_MAKE_WITH_FEATURES (GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY,
            GST_CUDA_OVERLAY_COMPOSITOR_FORMATS)));

typedef struct _OverlayCacheEntry
{
  GstVideoOverlayRectangle *rect;
  GstBuffer *cuda_buf;
  GstVideoInfo info;
  gboolean premul_alpha;
  gboolean owned_buf;
  GstCudaStream *last_stream;
} OverlayCacheEntry;

typedef struct _OverlayBufferSlot
{
  GstBuffer *cuda_buf;
  GstVideoInfo info;
  GstCudaStream *last_stream;
} OverlayBufferSlot;

struct _GstCudaOverlayCompositor
{
  GstCudaBaseTransform parent;

  GstCudaConverter *converter;
  GstCudaStream *other_stream;
  GstCudaContext *cache_context;

  gboolean downstream_supports_meta;

  /* Active cached overlays from the previous frame (OverlayCacheEntry *) */
  GList *overlays;

  /* Bounded LRU of reusable CUDA buffers for overlay textures (OverlayBufferSlot *) */
  GQueue unused_bufs;

  /* Reusable pinned host staging buffer for overlay uploads */
  guint8 *pinned_staging;
  gsize pinned_staging_size;
};

#define gst_cuda_overlay_compositor_parent_class parent_class
G_DEFINE_TYPE_WITH_CODE (GstCudaOverlayCompositor, gst_cuda_overlay_compositor,
    GST_TYPE_CUDA_BASE_TRANSFORM,
    GST_DEBUG_CATEGORY_INIT (gst_cuda_overlay_compositor_debug,
        "cudaoverlaycompositor", 0, "CUDA Video Overlay Compositor"));

static void
sync_stream_if_needed (GstCudaContext * context, GstCudaStream * stream)
{
  if (!context || !stream)
    return;

  if (gst_cuda_context_push (context)) {
    CuStreamSynchronize (gst_cuda_stream_get_handle (stream));
    gst_cuda_context_pop (NULL);
  }
}

static void
overlay_buffer_slot_free (OverlayBufferSlot * slot, GstCudaContext * context)
{
  if (!slot)
    return;

  sync_stream_if_needed (context, slot->last_stream);
  gst_clear_cuda_stream (&slot->last_stream);
  gst_clear_buffer (&slot->cuda_buf);
  g_free (slot);
}

static void
overlay_cache_entry_free (OverlayCacheEntry * entry, GstCudaContext * context)
{
  if (!entry)
    return;

  sync_stream_if_needed (context, entry->last_stream);
  gst_clear_cuda_stream (&entry->last_stream);
  gst_clear_buffer (&entry->cuda_buf);
  g_clear_pointer (&entry->rect, gst_video_overlay_rectangle_unref);
  g_free (entry);
}

static void
gst_cuda_overlay_compositor_clear_cache (GstCudaOverlayCompositor * self)
{
  GstCudaContext *ctx = self->cache_context;
  GList *l;
  OverlayBufferSlot *slot;

  for (l = self->overlays; l; l = l->next)
    overlay_cache_entry_free ((OverlayCacheEntry *) l->data, ctx);
  g_clear_pointer (&self->overlays, g_list_free);

  while ((slot = (OverlayBufferSlot *) g_queue_pop_head (&self->unused_bufs)) !=
      NULL) {
    overlay_buffer_slot_free (slot, ctx);
  }

  if (self->pinned_staging && ctx) {
    if (gst_cuda_context_push (ctx)) {
      CuMemFreeHost (self->pinned_staging);
      gst_cuda_context_pop (NULL);
    }
    self->pinned_staging = NULL;
    self->pinned_staging_size = 0;
  }

  gst_clear_object (&self->cache_context);
}

static void
gst_cuda_overlay_compositor_dispose (GObject * object)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (object);

  gst_cuda_overlay_compositor_clear_cache (self);
  gst_clear_object (&self->converter);
  gst_clear_cuda_stream (&self->other_stream);

  G_OBJECT_CLASS (parent_class)->dispose (object);
}

static gboolean
gst_cuda_overlay_compositor_start (GstBaseTransform * trans)
{
  /* Defer CUDA context and stream creation until non-passthrough caps are
   * negotiated so passthrough pipelines allocate no CUDA resources. */
  return TRUE;
}

static gboolean
gst_cuda_overlay_compositor_stop (GstBaseTransform * trans)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);

  gst_cuda_overlay_compositor_clear_cache (self);
  gst_clear_object (&self->converter);
  gst_clear_cuda_stream (&self->other_stream);

  return GST_BASE_TRANSFORM_CLASS (parent_class)->stop (trans);
}

static void
gst_cuda_overlay_compositor_before_transform (GstBaseTransform * trans,
    GstBuffer * buffer)
{
  if (gst_base_transform_is_passthrough (trans))
    return;

  GST_BASE_TRANSFORM_CLASS (parent_class)->before_transform (trans, buffer);
}

static GstCaps *
add_overlay_feature (const GstCaps * caps)
{
  GstCaps *new_caps = gst_caps_new_empty ();
  guint i, n = gst_caps_get_size (caps);

  for (i = 0; i < n; i++) {
    GstStructure *s = gst_caps_get_structure (caps, i);
    GstCapsFeatures *f = gst_caps_features_copy (gst_caps_get_features (caps,
            i));

    if (!gst_caps_features_is_any (f) &&
        !gst_caps_features_contains (f,
            GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION)) {
      gst_caps_features_add (f,
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION);
    }

    gst_caps_append_structure_full (new_caps, gst_structure_copy (s), f);
  }

  return new_caps;
}

static GstCaps *
remove_overlay_feature (const GstCaps * caps)
{
  GstCaps *new_caps = gst_caps_new_empty ();
  guint i, n = gst_caps_get_size (caps);

  for (i = 0; i < n; i++) {
    GstStructure *s = gst_caps_get_structure (caps, i);
    GstCapsFeatures *f = gst_caps_features_copy (gst_caps_get_features (caps,
            i));

    if (!gst_caps_features_is_any (f)) {
      gst_caps_features_remove (f,
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION);
    }

    gst_caps_append_structure_full (new_caps, gst_structure_copy (s), f);
  }

  return new_caps;
}

static GstCaps *
gst_cuda_overlay_compositor_transform_caps (GstBaseTransform * trans,
    GstPadDirection direction, GstCaps * caps, GstCaps * filter)
{
  GstCaps *tmp, *result;

  GST_DEBUG_OBJECT (trans,
      "Transforming caps %" GST_PTR_FORMAT " in direction %s", caps,
      (direction == GST_PAD_SINK) ? "sink" : "src");

  if (direction == GST_PAD_SINK) {
    /* Put caps without the overlay feature first so sinks with ANY caps
     * (e.g. fakesink) negotiate flattened frames, while peers whose caps
     * explicitly prefer the overlay feature keep passthrough via filter. */
    tmp = remove_overlay_feature (caps);
    tmp = gst_caps_merge (tmp, gst_caps_copy (caps));
  } else {
    /* Put caps with the overlay feature first so upstream overlay elements
     * (e.g. textoverlay) attach GstVideoOverlayCompositionMeta. */
    tmp = add_overlay_feature (caps);
    tmp = gst_caps_merge (tmp, gst_caps_copy (caps));
  }

  if (filter) {
    result = gst_caps_intersect_full (filter, tmp, GST_CAPS_INTERSECT_FIRST);
    gst_caps_unref (tmp);
  } else {
    result = tmp;
  }

  GST_DEBUG_OBJECT (trans, "Returning caps %" GST_PTR_FORMAT, result);

  return result;
}

static gboolean
gst_cuda_overlay_compositor_propose_allocation (GstBaseTransform * trans,
    GstQuery * decide_query, GstQuery * query)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (trans);
  GstCaps *caps = NULL;
  gboolean need_pool = FALSE;
  GstVideoInfo info;

  if (!GST_BASE_TRANSFORM_CLASS (parent_class)->propose_allocation (trans,
          decide_query, query))
    return FALSE;

  if (gst_base_transform_is_passthrough (trans))
    return TRUE;

  gst_query_parse_allocation (query, &caps, &need_pool);
  if (!caps)
    return FALSE;

  if (!gst_video_info_from_caps (&info, caps))
    return FALSE;

  if (need_pool && gst_query_get_n_allocation_pools (query) == 0 &&
      ctrans->context) {
    GstBufferPool *pool;
    GstStructure *config;
    guint size = GST_VIDEO_INFO_SIZE (&info);
    guint min = 0;
    guint max = 0;

    if (decide_query && gst_query_get_n_allocation_pools (decide_query) > 0) {
      gst_query_parse_nth_allocation_pool (decide_query, 0, NULL, NULL,
          &min, &max);
    }

    pool = gst_cuda_buffer_pool_new (ctrans->context);
    config = gst_buffer_pool_get_config (pool);
    if (self->other_stream) {
      gst_buffer_pool_config_set_cuda_stream (config, self->other_stream);
    } else if (ctrans->stream) {
      gst_buffer_pool_config_set_cuda_stream (config, ctrans->stream);
    }
    gst_buffer_pool_config_add_option (config,
        GST_BUFFER_POOL_OPTION_VIDEO_META);
    gst_buffer_pool_config_set_params (config, caps, size, min, max);

    if (!gst_buffer_pool_set_config (pool, config)) {
      GST_ERROR_OBJECT (self, "Failed to configure proposed CUDA buffer pool");
      gst_object_unref (pool);
      return FALSE;
    }

    config = gst_buffer_pool_get_config (pool);
    gst_buffer_pool_config_get_params (config, NULL, &size, NULL, NULL);
    gst_structure_free (config);

    gst_query_add_allocation_pool (query, pool, size, min, max);
    gst_object_unref (pool);
  }

  gst_query_add_allocation_meta (query, GST_VIDEO_META_API_TYPE, NULL);
  gst_query_add_allocation_meta (query,
      GST_VIDEO_OVERLAY_COMPOSITION_META_API_TYPE, NULL);

  return TRUE;
}

static gboolean
gst_cuda_overlay_compositor_decide_allocation (GstBaseTransform * trans,
    GstQuery * query)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (trans);
  GstCaps *outcaps = NULL;
  GstBufferPool *pool = NULL;
  guint size = 0, min = 0, max = 0;
  GstStructure *config;
  gboolean update_pool = FALSE;

  gst_query_parse_allocation (query, &outcaps, NULL);
  if (!outcaps)
    return FALSE;

  if (gst_query_get_n_allocation_pools (query) > 0) {
    gst_query_parse_nth_allocation_pool (query, 0, &pool, &size, &min, &max);
    if (pool) {
      if (!GST_IS_CUDA_BUFFER_POOL (pool) ||
          GST_CUDA_BUFFER_POOL (pool)->context != ctrans->context) {
        gst_clear_object (&pool);
      }
    }
    update_pool = TRUE;
  } else {
    GstVideoInfo vinfo;
    if (!gst_video_info_from_caps (&vinfo, outcaps))
      return FALSE;
    size = GST_VIDEO_INFO_SIZE (&vinfo);
  }

  if (!pool)
    pool = gst_cuda_buffer_pool_new (ctrans->context);

  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_add_option (config, GST_BUFFER_POOL_OPTION_VIDEO_META);
  gst_buffer_pool_config_set_params (config, outcaps, size, min, max);

  gst_clear_cuda_stream (&self->other_stream);
  self->other_stream = gst_buffer_pool_config_get_cuda_stream (config);
  if (self->other_stream) {
    GST_DEBUG_OBJECT (self, "Downstream provided CUDA stream");
  } else if (ctrans->stream) {
    gst_buffer_pool_config_set_cuda_stream (config, ctrans->stream);
  }

  if (!gst_buffer_pool_set_config (pool, config)) {
    GST_ERROR_OBJECT (self, "Failed to configure decided CUDA buffer pool");
    gst_object_unref (pool);
    return FALSE;
  }

  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_get_params (config, NULL, &size, NULL, NULL);
  gst_structure_free (config);

  if (update_pool)
    gst_query_set_nth_allocation_pool (query, 0, pool, size, min, max);
  else
    gst_query_add_allocation_pool (query, pool, size, min, max);

  gst_object_unref (pool);

  return GST_BASE_TRANSFORM_CLASS (parent_class)->decide_allocation (trans,
      query);
}

static gboolean
gst_cuda_overlay_compositor_set_caps (GstBaseTransform * trans,
    GstCaps * incaps, GstCaps * outcaps)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (trans);
  GstCapsFeatures *in_features, *out_features;
  gboolean in_has_meta, out_has_meta, passthrough;

  in_features = gst_caps_get_features (incaps, 0);
  out_features = gst_caps_get_features (outcaps, 0);

  in_has_meta = in_features && gst_caps_features_contains (in_features,
      GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION);
  out_has_meta = out_features && gst_caps_features_contains (out_features,
      GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION);
  passthrough = !in_has_meta || out_has_meta;

  self->downstream_supports_meta = out_has_meta;
  gst_base_transform_set_passthrough (trans, passthrough);

  GST_DEBUG_OBJECT (self,
      "incaps %" GST_PTR_FORMAT ", outcaps %" GST_PTR_FORMAT
      " (passthrough=%d, downstream_supports_meta=%d)",
      incaps, outcaps, passthrough, out_has_meta);

  if (passthrough) {
    GstVideoInfo in_info, out_info;

    if (!gst_video_info_from_caps (&in_info, incaps) ||
        !gst_video_info_from_caps (&out_info, outcaps)) {
      GST_ERROR_OBJECT (self, "Invalid caps");
      return FALSE;
    }

    ctrans->in_info = in_info;
    ctrans->out_info = out_info;

    gst_cuda_overlay_compositor_clear_cache (self);
    gst_clear_object (&self->converter);
    gst_clear_cuda_stream (&self->other_stream);
    gst_clear_cuda_stream (&ctrans->stream);

    return TRUE;
  }

  if (!ctrans->context) {
    if (!gst_cuda_ensure_element_context (GST_ELEMENT_CAST (ctrans),
            ctrans->device_id, &ctrans->context)) {
      GST_ERROR_OBJECT (self, "Failed to get CUDA context");
      return FALSE;
    }
  }

  return GST_BASE_TRANSFORM_CLASS (parent_class)->set_caps (trans, incaps,
      outcaps);
}

static gboolean
gst_cuda_overlay_compositor_set_info (GstCudaBaseTransform * btrans,
    GstCaps * incaps, GstVideoInfo * in_info, GstCaps * outcaps,
    GstVideoInfo * out_info)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (btrans);

  gst_clear_object (&self->converter);

  if (self->cache_context != btrans->context) {
    gst_cuda_overlay_compositor_clear_cache (self);
    if (btrans->context)
      self->cache_context = gst_object_ref (btrans->context);
  }

  return TRUE;
}

static gboolean
gst_cuda_overlay_compositor_transform_meta (GstBaseTransform * trans,
    GstBuffer * outbuf, GstMeta * meta, GstBuffer * inbuf)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);

  if (!self->downstream_supports_meta &&
      meta->info->api == GST_VIDEO_OVERLAY_COMPOSITION_META_API_TYPE) {
    return FALSE;
  }

  return GST_BASE_TRANSFORM_CLASS (parent_class)->transform_meta (trans,
      outbuf, meta, inbuf);
}

static gboolean
remove_overlay_meta_foreach (GstBuffer * buffer, GstMeta ** meta,
    gpointer user_data)
{
  if ((*meta)->info->api == GST_VIDEO_OVERLAY_COMPOSITION_META_API_TYPE)
    *meta = NULL;

  return TRUE;
}

static void
inspect_buffer_overlays (GstBuffer * buf, gboolean * has_meta,
    gboolean * has_rect)
{
  gpointer state = NULL;
  GstMeta *meta;

  *has_meta = FALSE;
  *has_rect = FALSE;

  while ((meta = gst_buffer_iterate_meta_filtered (buf, &state,
              GST_VIDEO_OVERLAY_COMPOSITION_META_API_TYPE)) != NULL) {
    GstVideoOverlayCompositionMeta *ometa =
        (GstVideoOverlayCompositionMeta *) meta;

    *has_meta = TRUE;
    if (ometa->overlay &&
        gst_video_overlay_composition_n_rectangles (ometa->overlay) > 0) {
      *has_rect = TRUE;
      break;
    }
  }
}

static gboolean
gst_cuda_overlay_compositor_ensure_converter (GstCudaOverlayCompositor * self)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GstVideoInfo in_info;

  if (self->converter)
    return TRUE;

  gst_video_info_init (&in_info);
  gst_video_info_set_format (&in_info, GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB,
      1, 1);

  self->converter = gst_cuda_converter_new (ctrans->context, &in_info,
      &ctrans->out_info, NULL);
  if (!self->converter) {
    GST_ERROR_OBJECT (self, "Failed to create CUDA converter for %s -> %s",
        gst_video_format_to_string (GST_VIDEO_INFO_FORMAT (&in_info)),
        gst_video_format_to_string (GST_VIDEO_INFO_FORMAT (&ctrans->out_info)));
    return FALSE;
  }

  g_object_set (self->converter, "blend", TRUE, "fill-border", FALSE, NULL);

  return TRUE;
}

static GstBuffer *
acquire_overlay_cuda_buffer (GstCudaOverlayCompositor * self,
    const GstVideoInfo * info, GstCudaStream * upload_stream,
    GstVideoInfo * out_info)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GList *l;
  GstMemory *mem;
  GstCudaMemory *cmem;
  GstBuffer *buf;

  for (l = self->unused_bufs.head; l; l = l->next) {
    OverlayBufferSlot *slot = (OverlayBufferSlot *) l->data;

    if (GST_VIDEO_INFO_FORMAT (&slot->info) == GST_VIDEO_INFO_FORMAT (info) &&
        GST_VIDEO_INFO_WIDTH (&slot->info) == GST_VIDEO_INFO_WIDTH (info) &&
        GST_VIDEO_INFO_HEIGHT (&slot->info) == GST_VIDEO_INFO_HEIGHT (info)) {
      g_queue_delete_link (&self->unused_bufs, l);
      if (slot->last_stream && slot->last_stream != upload_stream)
        sync_stream_if_needed (ctrans->context, slot->last_stream);
      gst_clear_cuda_stream (&slot->last_stream);
      buf = slot->cuda_buf;
      *out_info = slot->info;
      g_free (slot);
      return buf;
    }
  }

  mem = gst_cuda_allocator_alloc (NULL, ctrans->context, NULL, info);
  if (!mem) {
    GST_ERROR_OBJECT (self, "Failed to allocate CUDA memory for overlay %dx%d",
        GST_VIDEO_INFO_WIDTH (info), GST_VIDEO_INFO_HEIGHT (info));
    return NULL;
  }

  cmem = GST_CUDA_MEMORY_CAST (mem);
  *out_info = cmem->info;

  buf = gst_buffer_new ();
  gst_buffer_append_memory (buf, mem);
  gst_buffer_add_video_meta_full (buf, GST_VIDEO_FRAME_FLAG_NONE,
      GST_VIDEO_INFO_FORMAT (&cmem->info),
      GST_VIDEO_INFO_WIDTH (&cmem->info),
      GST_VIDEO_INFO_HEIGHT (&cmem->info),
      GST_VIDEO_INFO_N_PLANES (&cmem->info),
      cmem->info.offset, cmem->info.stride);

  return buf;
}

static OverlayCacheEntry *
gst_cuda_overlay_compositor_upload_rect (GstCudaOverlayCompositor * self,
    GstVideoOverlayRectangle * rect, GstCudaStream * upload_stream)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GstVideoOverlayFormatFlags rect_flags, req_flags;
  gboolean premul = FALSE;
  GstBuffer *overlay_buf;
  GstVideoMeta *vmeta;
  GstMemory *first_mem;
  GstVideoInfo src_info, cuda_info;
  GstBuffer *cuda_buf = NULL;
  OverlayCacheEntry *entry;
  gboolean owned_buf = TRUE;

  rect_flags = gst_video_overlay_rectangle_get_flags (rect);
  req_flags = GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE;
  if (rect_flags & GST_VIDEO_OVERLAY_FORMAT_FLAG_PREMULTIPLIED_ALPHA) {
    req_flags |= GST_VIDEO_OVERLAY_FORMAT_FLAG_PREMULTIPLIED_ALPHA;
    premul = TRUE;
  }
  if (rect_flags & GST_VIDEO_OVERLAY_FORMAT_FLAG_GLOBAL_ALPHA)
    req_flags |= GST_VIDEO_OVERLAY_FORMAT_FLAG_GLOBAL_ALPHA;

  overlay_buf =
      gst_video_overlay_rectangle_get_pixels_unscaled_argb (rect, req_flags);
  if (!overlay_buf) {
    GST_ERROR_OBJECT (self, "Failed to get pixels from overlay rectangle");
    return NULL;
  }

  vmeta = gst_buffer_get_video_meta (overlay_buf);
  if (!vmeta) {
    GST_ERROR_OBJECT (self, "Overlay rectangle buffer has no GstVideoMeta");
    return NULL;
  }

  if (vmeta->format != GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB ||
      vmeta->width == 0 || vmeta->height == 0) {
    GST_ERROR_OBJECT (self, "Unexpected overlay format %s (%ux%u)",
        gst_video_format_to_string (vmeta->format), vmeta->width,
        vmeta->height);
    return NULL;
  }

  gst_video_info_init (&src_info);
  gst_video_info_set_format (&src_info, vmeta->format, vmeta->width,
      vmeta->height);

  /* Zero-copy reuse if upstream already provided CUDA memory on our context */
  first_mem = gst_buffer_n_memory (overlay_buf) == 1 ?
      gst_buffer_peek_memory (overlay_buf, 0) : NULL;
  if (first_mem && gst_is_cuda_memory (first_mem) &&
      GST_CUDA_MEMORY_CAST (first_mem)->context == ctrans->context) {
    GstCudaMemory *cmem = GST_CUDA_MEMORY_CAST (first_mem);
    if (gst_cuda_memory_get_stream (cmem) != upload_stream)
      gst_cuda_memory_sync (cmem);
    cuda_buf = gst_buffer_ref (overlay_buf);
    cuda_info = cmem->info;
    owned_buf = FALSE;
  } else {
    GstMapInfo src_map, dst_map;
    gpointer src_data = NULL;
    gint src_stride = 0;
    GstMemory *dst_mem;
    CUDA_MEMCPY2D copy_params;
    CUstream cu_stream;
    gsize row_bytes, total_bytes;
    const guint8 *upload_src;
    gsize upload_pitch;
    CUresult cu_ret;

    cuda_buf = acquire_overlay_cuda_buffer (self, &src_info, upload_stream,
        &cuda_info);
    if (!cuda_buf)
      return NULL;

    if (!gst_video_meta_map (vmeta, 0, &src_map, &src_data, &src_stride,
            GST_MAP_READ)) {
      GST_ERROR_OBJECT (self, "Failed to map overlay rectangle pixels");
      gst_buffer_unref (cuda_buf);
      return NULL;
    }

    row_bytes = (gsize) vmeta->width * 4;
    total_bytes = row_bytes * vmeta->height;

    /* Stage pageable overlay pixels through a reusable pinned host buffer to
     * avoid synchronous pageable-copy driver lock contention. */
    if (!self->cache_context)
      self->cache_context = gst_object_ref (ctrans->context);

    if (total_bytes > self->pinned_staging_size) {
      if (gst_cuda_context_push (ctrans->context)) {
        if (self->pinned_staging) {
          CuMemFreeHost (self->pinned_staging);
          self->pinned_staging = NULL;
          self->pinned_staging_size = 0;
        }
        if (CuMemAllocHost ((void **) &self->pinned_staging,
                total_bytes) == CUDA_SUCCESS) {
          self->pinned_staging_size = total_bytes;
        } else {
          self->pinned_staging = NULL;
          self->pinned_staging_size = 0;
        }
        gst_cuda_context_pop (NULL);
      }
    }

    if (self->pinned_staging && total_bytes <= self->pinned_staging_size) {
      if ((gsize) src_stride == row_bytes) {
        memcpy (self->pinned_staging, src_data, total_bytes);
      } else {
        guint y;
        const guint8 *s = (const guint8 *) src_data;
        guint8 *d = self->pinned_staging;
        for (y = 0; y < vmeta->height; y++) {
          memcpy (d, s, row_bytes);
          d += row_bytes;
          s += src_stride;
        }
      }
      upload_src = self->pinned_staging;
      upload_pitch = row_bytes;
    } else {
      upload_src = (const guint8 *) src_data;
      upload_pitch = src_stride;
    }

    dst_mem = gst_buffer_peek_memory (cuda_buf, 0);
    if (!gst_memory_map (dst_mem, &dst_map, GST_MAP_WRITE_CUDA)) {
      GST_ERROR_OBJECT (self, "Failed to map overlay CUDA memory");
      gst_video_meta_unmap (vmeta, 0, &src_map);
      gst_buffer_unref (cuda_buf);
      return NULL;
    }

    if (!gst_cuda_context_push (ctrans->context)) {
      GST_ERROR_OBJECT (self, "Failed to push CUDA context");
      gst_memory_unmap (dst_mem, &dst_map);
      gst_video_meta_unmap (vmeta, 0, &src_map);
      gst_buffer_unref (cuda_buf);
      return NULL;
    }

    memset (&copy_params, 0, sizeof (copy_params));
    copy_params.srcMemoryType = CU_MEMORYTYPE_HOST;
    copy_params.srcHost = upload_src;
    copy_params.srcPitch = upload_pitch;
    copy_params.dstMemoryType = CU_MEMORYTYPE_DEVICE;
    copy_params.dstDevice = (CUdeviceptr) dst_map.data;
    copy_params.dstPitch = cuda_info.stride[0];
    copy_params.WidthInBytes = row_bytes;
    copy_params.Height = vmeta->height;

    cu_stream = gst_cuda_stream_get_handle (upload_stream);
    cu_ret = CuMemcpy2DAsync (&copy_params, cu_stream);
    if (gst_cuda_result (cu_ret)) {
      /* Sync upload stream so staging buffer and host pixels are safe to reuse
       * immediately, and any stream can sample the uploaded texture. */
      cu_ret = CuStreamSynchronize (cu_stream);
      gst_cuda_result (cu_ret);
    }

    gst_cuda_context_pop (NULL);
    GST_MEMORY_FLAG_UNSET (dst_mem, GST_CUDA_MEMORY_TRANSFER_NEED_SYNC);
    gst_memory_unmap (dst_mem, &dst_map);
    gst_video_meta_unmap (vmeta, 0, &src_map);

    if (cu_ret != CUDA_SUCCESS) {
      GST_ERROR_OBJECT (self, "Failed to upload overlay rectangle to CUDA");
      gst_buffer_unref (cuda_buf);
      return NULL;
    }
  }

  entry = g_new0 (OverlayCacheEntry, 1);
  entry->rect = gst_video_overlay_rectangle_ref (rect);
  entry->cuda_buf = cuda_buf;
  entry->info = cuda_info;
  entry->premul_alpha = premul;
  entry->owned_buf = owned_buf;

  return entry;
}

static gint
find_cache_entry_by_rect (gconstpointer a, gconstpointer b)
{
  const OverlayCacheEntry *entry = (const OverlayCacheEntry *) a;
  const GstVideoOverlayRectangle *rect = (const GstVideoOverlayRectangle *) b;

  return (entry->rect == rect) ? 0 : 1;
}

static void
retire_unused_overlays (GstCudaOverlayCompositor * self, GList * unused)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GList *l;

  for (l = unused; l; l = l->next) {
    OverlayCacheEntry *entry = (OverlayCacheEntry *) l->data;

    if (entry->owned_buf &&
        g_queue_get_length (&self->unused_bufs) < MAX_UNUSED_OVERLAY_BUFS) {
      OverlayBufferSlot *slot = g_new0 (OverlayBufferSlot, 1);
      slot->cuda_buf = g_steal_pointer (&entry->cuda_buf);
      slot->info = entry->info;
      slot->last_stream = g_steal_pointer (&entry->last_stream);
      g_queue_push_head (&self->unused_bufs, slot);
      g_clear_pointer (&entry->rect, gst_video_overlay_rectangle_unref);
      g_free (entry);
    } else {
      overlay_cache_entry_free (entry, ctrans->context);
    }
  }

  g_list_free (unused);
}

static gboolean
copy_cuda_frame (GstCudaOverlayCompositor * self, GstBuffer * inbuf,
    GstBuffer * outbuf, GstCudaStream * selected_stream)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GstMemory *in_mem = gst_buffer_peek_memory (inbuf, 0);
  GstMemory *out_mem = gst_buffer_peek_memory (outbuf, 0);
  GstCudaMemory *in_cmem = GST_CUDA_MEMORY_CAST (in_mem);
  GstCudaMemory *out_cmem = GST_CUDA_MEMORY_CAST (out_mem);
  const GstVideoInfo *in_info = gst_buffer_get_video_meta (inbuf) ?
      &ctrans->in_info : &in_cmem->info;
  const GstVideoInfo *out_info = gst_buffer_get_video_meta (outbuf) ?
      &ctrans->out_info : &out_cmem->info;
  GstVideoFrame in_frame, out_frame;
  gboolean ret = TRUE;

  if (in_cmem->context != out_cmem->context) {
    /* Cross-device copy fallback via system memory staging */
    if (!gst_video_frame_map (&in_frame, in_info, inbuf, GST_MAP_READ))
      return FALSE;
    if (!gst_video_frame_map (&out_frame, out_info, outbuf, GST_MAP_WRITE)) {
      gst_video_frame_unmap (&in_frame);
      return FALSE;
    }
    ret = gst_video_frame_copy (&out_frame, &in_frame);
    gst_video_frame_unmap (&out_frame);
    gst_video_frame_unmap (&in_frame);
    return ret;
  }

  if (!gst_video_frame_map (&in_frame, in_info, inbuf, GST_MAP_READ_CUDA))
    return FALSE;

  if (!gst_video_frame_map (&out_frame, out_info, outbuf, GST_MAP_WRITE_CUDA)) {
    gst_video_frame_unmap (&in_frame);
    return FALSE;
  }

  if (!gst_cuda_context_push (ctrans->context)) {
    gst_video_frame_unmap (&out_frame);
    gst_video_frame_unmap (&in_frame);
    return FALSE;
  }

  {
    CUstream cu_stream = gst_cuda_stream_get_handle (selected_stream);
    guint i, n_planes = GST_VIDEO_FRAME_N_PLANES (&in_frame);

    for (i = 0; i < n_planes; i++) {
      CUDA_MEMCPY2D params;
      gsize width_in_bytes;
      gint pstride = GST_VIDEO_FRAME_COMP_PSTRIDE (&in_frame, i);

      if (pstride > 0) {
        width_in_bytes = (gsize) GST_VIDEO_FRAME_COMP_WIDTH (&in_frame, i) *
            (gsize) pstride;
      } else {
        width_in_bytes = (gsize) MIN (GST_VIDEO_FRAME_PLANE_STRIDE (&in_frame,
                i), GST_VIDEO_FRAME_PLANE_STRIDE (&out_frame, i));
      }

      memset (&params, 0, sizeof (params));
      params.srcMemoryType = CU_MEMORYTYPE_DEVICE;
      params.srcDevice = (CUdeviceptr) GST_VIDEO_FRAME_PLANE_DATA (&in_frame,
          i);
      params.srcPitch = GST_VIDEO_FRAME_PLANE_STRIDE (&in_frame, i);
      params.dstMemoryType = CU_MEMORYTYPE_DEVICE;
      params.dstDevice = (CUdeviceptr) GST_VIDEO_FRAME_PLANE_DATA (&out_frame,
          i);
      params.dstPitch = GST_VIDEO_FRAME_PLANE_STRIDE (&out_frame, i);
      params.WidthInBytes = width_in_bytes;
      params.Height = GST_VIDEO_FRAME_COMP_HEIGHT (&in_frame, i);

      if (!gst_cuda_result (CuMemcpy2DAsync (&params, cu_stream))) {
        ret = FALSE;
        break;
      }
    }
  }

  gst_cuda_context_pop (NULL);
  gst_video_frame_unmap (&out_frame);
  gst_video_frame_unmap (&in_frame);

  return ret;
}

static gboolean
blend_overlays_onto_frame (GstCudaOverlayCompositor * self,
    GstBuffer * meta_buf, GstBuffer * dst_buf, GstCudaStream * selected_stream)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);
  GstCudaMemory *dst_cmem =
      GST_CUDA_MEMORY_CAST (gst_buffer_peek_memory (dst_buf, 0));
  const GstVideoInfo *dst_info = gst_buffer_get_video_meta (dst_buf) ?
      &ctrans->out_info : &dst_cmem->info;
  GstVideoFrame dst_frame;
  GList *prev_overlays;
  GList *active_overlays = NULL;
  gpointer state = NULL;
  GstMeta *meta;
  gboolean ret = TRUE;

  if (!gst_cuda_overlay_compositor_ensure_converter (self))
    return FALSE;

  if (!gst_video_frame_map (&dst_frame, dst_info, dst_buf, GST_MAP_WRITE_CUDA)) {
    GST_ERROR_OBJECT (self, "Failed to map destination CUDA frame");
    return FALSE;
  }

  prev_overlays = g_steal_pointer (&self->overlays);

  while (ret && (meta = gst_buffer_iterate_meta_filtered (meta_buf, &state,
              GST_VIDEO_OVERLAY_COMPOSITION_META_API_TYPE)) != NULL) {
    GstVideoOverlayCompositionMeta *ometa =
        (GstVideoOverlayCompositionMeta *) meta;
    guint i, n_rects;

    if (!ometa->overlay)
      continue;

    n_rects = gst_video_overlay_composition_n_rectangles (ometa->overlay);
    for (i = 0; i < n_rects; i++) {
      GstVideoOverlayRectangle *rect =
          gst_video_overlay_composition_get_rectangle (ometa->overlay, i);
      gint render_x = 0, render_y = 0;
      guint render_w = 0, render_h = 0;
      gfloat global_alpha = 1.0f;
      GstVideoOverlayFormatFlags rect_flags;
      GList *found;
      OverlayCacheEntry *entry;
      GstVideoFrame ov_frame;

      if (!gst_video_overlay_rectangle_get_render_rectangle (rect,
              &render_x, &render_y, &render_w, &render_h)) {
        continue;
      }

      if (render_w == 0 || render_h == 0)
        continue;

      if (render_x >= GST_VIDEO_FRAME_WIDTH (&dst_frame) ||
          render_y >= GST_VIDEO_FRAME_HEIGHT (&dst_frame) ||
          (gint64) render_x + (gint64) render_w <= 0 ||
          (gint64) render_y + (gint64) render_h <= 0) {
        continue;
      }

      rect_flags = gst_video_overlay_rectangle_get_flags (rect);
      if (rect_flags & GST_VIDEO_OVERLAY_FORMAT_FLAG_GLOBAL_ALPHA) {
        global_alpha = gst_video_overlay_rectangle_get_global_alpha (rect);
        if (global_alpha <= 0.0f)
          continue;
      }

      found = g_list_find_custom (prev_overlays, rect,
          find_cache_entry_by_rect);
      if (found) {
        entry = (OverlayCacheEntry *) found->data;
        prev_overlays = g_list_remove_link (prev_overlays, found);
        active_overlays = g_list_concat (found, active_overlays);
      } else {
        found = g_list_find_custom (active_overlays, rect,
            find_cache_entry_by_rect);
        if (found) {
          entry = (OverlayCacheEntry *) found->data;
        } else {
          entry =
              gst_cuda_overlay_compositor_upload_rect (self, rect,
              selected_stream);
          if (!entry) {
            ret = FALSE;
            break;
          }
          active_overlays = g_list_prepend (active_overlays, entry);
        }
      }

      /* Wait for pending reads when switching streams */
      if (entry->last_stream != selected_stream)
        sync_stream_if_needed (ctrans->context, entry->last_stream);

      if (!gst_video_frame_map (&ov_frame, &entry->info, entry->cuda_buf,
              GST_MAP_READ_CUDA)) {
        GST_ERROR_OBJECT (self, "Failed to map overlay CUDA frame");
        ret = FALSE;
        break;
      }

      g_object_set (self->converter,
          "src-x", 0, "src-y", 0,
          "src-width", GST_VIDEO_INFO_WIDTH (&entry->info),
          "src-height", GST_VIDEO_INFO_HEIGHT (&entry->info),
          "dest-x", render_x, "dest-y", render_y,
          "dest-width", (gint) render_w, "dest-height", (gint) render_h,
          "alpha", (gdouble) global_alpha,
          "blend", TRUE,
          "src-alpha-mode", entry->premul_alpha ?
          GST_CUDA_CONVERTER_ALPHA_MODE_PREMULTIPLIED :
          GST_CUDA_CONVERTER_ALPHA_MODE_STRAIGHT, NULL);

      if (!gst_cuda_converter_convert_frame (self->converter, selected_stream,
              &ov_frame, &dst_frame)) {
        GST_ERROR_OBJECT (self, "Failed to blend overlay rectangle");
        gst_video_frame_unmap (&ov_frame);
        ret = FALSE;
        break;
      }

      gst_video_frame_unmap (&ov_frame);

      if (entry->last_stream != selected_stream) {
        gst_clear_cuda_stream (&entry->last_stream);
        if (selected_stream)
          entry->last_stream = gst_cuda_stream_ref (selected_stream);
      }
    }
  }

  self->overlays = active_overlays;
  retire_unused_overlays (self, prev_overlays);

  gst_video_frame_unmap (&dst_frame);

  return ret;
}

static GstCudaStream *
gst_cuda_overlay_compositor_ensure_stream (GstCudaOverlayCompositor * self)
{
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (self);

  if (!ctrans->stream && ctrans->context) {
    ctrans->stream = gst_cuda_stream_new (ctrans->context);
    if (!ctrans->stream) {
      GST_WARNING_OBJECT (self,
          "Could not create CUDA stream, will use default stream");
    }
  }

  return ctrans->stream;
}

static GstFlowReturn
gst_cuda_overlay_compositor_generate_output (GstBaseTransform * trans,
    GstBuffer ** outbuf)
{
  GstCudaOverlayCompositor *self = GST_CUDA_OVERLAY_COMPOSITOR (trans);
  GstCudaBaseTransform *ctrans = GST_CUDA_BASE_TRANSFORM (trans);
  GstBuffer *inbuf;
  GstBuffer *dst_buf = NULL;
  GstMemory *in_mem;
  GstCudaMemory *in_cmem, *dst_cmem;
  GstCudaStream *in_stream, *dst_stream, *selected_stream = NULL;
  gboolean has_meta = FALSE, has_rect = FALSE;
  gboolean can_inplace;

  if (!trans->queued_buf)
    return GST_FLOW_OK;

  inbuf = trans->queued_buf;
  trans->queued_buf = NULL;

  if (gst_base_transform_is_passthrough (trans) ||
      self->downstream_supports_meta) {
    *outbuf = inbuf;
    return GST_FLOW_OK;
  }

  inspect_buffer_overlays (inbuf, &has_meta, &has_rect);
  if (!has_rect) {
    if (has_meta) {
      inbuf = gst_buffer_make_writable (inbuf);
      gst_buffer_foreach_meta (inbuf, remove_overlay_meta_foreach, NULL);
    }
    *outbuf = inbuf;
    return GST_FLOW_OK;
  }

  if (gst_buffer_n_memory (inbuf) != 1) {
    GST_ERROR_OBJECT (self, "Expected single-memory CUDA buffer, got %u",
        gst_buffer_n_memory (inbuf));
    gst_buffer_unref (inbuf);
    return GST_FLOW_ERROR;
  }

  in_mem = gst_buffer_peek_memory (inbuf, 0);
  if (!gst_is_cuda_memory (in_mem)) {
    GST_ERROR_OBJECT (self, "Input buffer is not CUDA memory");
    gst_buffer_unref (inbuf);
    return GST_FLOW_ERROR;
  }

  in_cmem = GST_CUDA_MEMORY_CAST (in_mem);
  in_stream = gst_cuda_memory_get_stream (in_cmem);

  can_inplace = gst_buffer_is_writable (inbuf) &&
      gst_memory_is_writable (in_mem) && in_cmem->context == ctrans->context;

  /* CUDA map may submit upload task which is async too. Schedule upload here
   * and sync later if needed */
  if (!can_inplace && in_cmem->context == ctrans->context) {
    GstMapInfo map;

    if (!gst_memory_map (in_mem, &map, GST_MAP_READ_CUDA)) {
      GST_ERROR_OBJECT (self, "Failed to map input CUDA memory");
      gst_buffer_unref (inbuf);
      return GST_FLOW_ERROR;
    }
    gst_memory_unmap (in_mem, &map);
  }

  if (can_inplace) {
    dst_buf = inbuf;
    dst_cmem = in_cmem;
    dst_stream = in_stream;
    selected_stream = dst_stream ? dst_stream :
        gst_cuda_overlay_compositor_ensure_stream (self);
    if (in_stream != selected_stream)
      gst_cuda_memory_sync (in_cmem);
  } else {
    GstMemory *dst_mem;
    GstFlowReturn flow;

    flow = GST_BASE_TRANSFORM_CLASS (parent_class)->prepare_output_buffer
        (trans, inbuf, &dst_buf);
    if (flow != GST_FLOW_OK) {
      gst_buffer_unref (inbuf);
      return flow;
    }

    if (gst_buffer_n_memory (dst_buf) != 1 ||
        !gst_is_cuda_memory (dst_mem = gst_buffer_peek_memory (dst_buf, 0))) {
      GST_ERROR_OBJECT (self, "Prepared output buffer is not CUDA memory");
      gst_buffer_unref (inbuf);
      gst_buffer_unref (dst_buf);
      return GST_FLOW_ERROR;
    }

    dst_cmem = GST_CUDA_MEMORY_CAST (dst_mem);
    dst_stream = gst_cuda_memory_get_stream (dst_cmem);

    if (!dst_stream) {
      selected_stream = in_stream ? in_stream :
          gst_cuda_overlay_compositor_ensure_stream (self);
    } else {
      selected_stream = dst_stream;
    }

    if (in_stream != selected_stream)
      gst_cuda_memory_sync (in_cmem);

    if (!copy_cuda_frame (self, inbuf, dst_buf, selected_stream)) {
      GST_ERROR_OBJECT (self, "Failed to copy non-writable CUDA frame");
      gst_buffer_unref (inbuf);
      gst_buffer_unref (dst_buf);
      return GST_FLOW_ERROR;
    }
  }

  if (!blend_overlays_onto_frame (self, inbuf, dst_buf, selected_stream)) {
    if (dst_buf != inbuf)
      gst_buffer_unref (dst_buf);
    gst_buffer_unref (inbuf);
    return GST_FLOW_ERROR;
  }

  if (selected_stream != dst_stream || selected_stream != in_stream) {
    GST_MEMORY_FLAG_UNSET (dst_cmem, GST_CUDA_MEMORY_TRANSFER_NEED_SYNC);
    if (gst_cuda_context_push (ctrans->context)) {
      CuStreamSynchronize (gst_cuda_stream_get_handle (selected_stream));
      gst_cuda_context_pop (NULL);
    }
  }

  if (dst_buf == inbuf) {
    gst_buffer_foreach_meta (dst_buf, remove_overlay_meta_foreach, NULL);
  } else {
    gst_buffer_unref (inbuf);
  }

  *outbuf = dst_buf;
  return GST_FLOW_OK;
}

static GstFlowReturn
gst_cuda_overlay_compositor_transform (GstBaseTransform * trans,
    GstBuffer * inbuf, GstBuffer * outbuf)
{
  g_assert_not_reached ();
  return GST_FLOW_ERROR;
}

static void
gst_cuda_overlay_compositor_class_init (GstCudaOverlayCompositorClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
  GstBaseTransformClass *trans_class = GST_BASE_TRANSFORM_CLASS (klass);
  GstCudaBaseTransformClass *ctrans_class =
      GST_CUDA_BASE_TRANSFORM_CLASS (klass);

  gobject_class->dispose = gst_cuda_overlay_compositor_dispose;

  gst_element_class_add_static_pad_template (element_class, &sink_template);
  gst_element_class_add_static_pad_template (element_class, &src_template);

  gst_element_class_set_static_metadata (element_class,
      "CUDA Video Overlay Compositor",
      "Filter/Effect/Video/Hardware",
      "Blends GstVideoOverlayCompositionMeta onto CUDA video frames",
      "Nirbheek Chauhan");

  trans_class->passthrough_on_same_caps = FALSE;
  trans_class->transform_ip_on_passthrough = FALSE;

  trans_class->start = GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_start);
  trans_class->stop = GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_stop);
  trans_class->before_transform =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_before_transform);
  trans_class->set_caps =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_set_caps);
  trans_class->transform_caps =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_transform_caps);
  trans_class->propose_allocation =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_propose_allocation);
  trans_class->decide_allocation =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_decide_allocation);
  trans_class->transform_meta =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_transform_meta);
  trans_class->transform =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_transform);
  trans_class->generate_output =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_generate_output);

  ctrans_class->set_info =
      GST_DEBUG_FUNCPTR (gst_cuda_overlay_compositor_set_info);
}

static void
gst_cuda_overlay_compositor_init (GstCudaOverlayCompositor * self)
{
  g_queue_init (&self->unused_bufs);
}

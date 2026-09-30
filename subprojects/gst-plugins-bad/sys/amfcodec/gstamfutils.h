/* GStreamer
 * Copyright (C) 2022 Seungha Yang <seungha@centricular.com>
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

#include <gst/gst.h>
#include <gst/video/video.h>
#include <core/Result.h>
#include <core/Context.h>
#include <core/Surface.h>

#ifdef __cplusplus
using namespace amf;
#endif

G_BEGIN_DECLS

/**
 * GstAmfApi:
 * @GST_AMF_API_AUTO: Resolved from negotiated caps at set_caps()/
 *   set_format() time; falls back to a concrete default (see
 *   gst_amf_get_concrete_default_api()) when caps carry no D3D/Vulkan
 *   memory feature hint (e.g. plain system memory).
 * @GST_AMF_API_D3D11: Direct3D 11
 * @GST_AMF_API_D3D12: Direct3D 12
 * @GST_AMF_API_VULKAN: Vulkan
 *
 * Native graphics API the AMF context is opened with. Exactly one
 * concrete backend (never AUTO itself) is active per element instance
 * once resolved.
 *
 * Since: 1.30
 */
typedef enum {
  GST_AMF_API_AUTO,
  GST_AMF_API_D3D11,
  GST_AMF_API_D3D12,
  GST_AMF_API_VULKAN,
} GstAmfApi;

#define GST_TYPE_AMF_API (gst_amf_api_get_type ())
GType gst_amf_api_get_type (void);

#define GST_AMF_DEFAULT_API GST_AMF_API_AUTO

GstAmfApi     gst_amf_get_default_api (void);

GstAmfApi     gst_amf_get_concrete_default_api (void);

/* Configured (raw, from the GST_AMF_API env var, may be AUTO) vs.
 * resolved (concrete, never AUTO) api state. Embed in a backend-specific
 * private struct; see gstamfutils.cpp for the functions that operate on
 * it. */
typedef struct _GstAmfApiState
{
  /* Raw configured api, from gst_amf_get_default_api() (the GST_AMF_API
   * env var); may be GST_AMF_API_AUTO. Pipeline-wide -- there is no
   * per-element override. */
  GstAmfApi configured;
  /* The concrete backend actually in use -- never AUTO. Equal to
   * configured when that's already concrete; resolved separately when
   * configured is AUTO. All internal dispatch should read this field,
   * never configured. */
  GstAmfApi active;
} GstAmfApiState;

void gst_amf_api_state_init (GstAmfApiState * state);

void gst_amf_resolve_active_api (GstAmfApiState * state);

void gst_amf_resolve_active_api_from_caps (GstAmfApiState * state,
    GstCaps * caps);

void gst_amf_check_caps_api_mismatch (GstElement * element,
    GstAmfApiState * state, GstCaps * in_caps, GstCaps * out_caps);

GstCaps *     gst_amf_filter_caps_by_api (GstCaps * caps, GstAmfApi api);

GstCaps *     gst_amf_get_supported_memory_caps (const gchar * caps_str,
    gpointer comp);

gboolean      gst_amf_init_once (void);

gpointer      gst_amf_get_factory (void);

guint64       gst_amf_get_version (void);

gboolean      gst_amf_context_new (GstElement * element, AMFContext ** context);

AMF_RESULT    gst_amf_surface_from_host_native (GstElement * element,
    AMFContext * context, GstBuffer * inbuf, const GstVideoInfo * info,
    AMF_SURFACE_FORMAT fmt, GstMapInfo * map, AMFSurface ** surface);

gboolean      gst_amf_copy_host_surface_planes (GstVideoFrame * frame,
    AMFSurface * surface, gboolean frame_to_surface);

AMF_RESULT    gst_amf_surface_from_host_copy (GstElement * element,
    AMFContext * context, GstBuffer * inbuf, const GstVideoInfo * info,
    AMF_SURFACE_FORMAT fmt, AMFSurface ** surface);

void          gst_amf_get_adapter_id_from_devices (GPtrArray * devices,
    gint64 * adapter_luid, guint * device_index);

const gchar * gst_amf_result_to_string (AMF_RESULT result);
#define GST_AMF_RESULT_FORMAT "s (%d)"
#define GST_AMF_RESULT_ARGS(r) gst_amf_result_to_string (r), r

#ifndef GST_DISABLE_GST_DEBUG

#define GST_CAT_LEVEL_LOG_ARRAY(cat,level,objects,...) G_STMT_START { \
  if (G_UNLIKELY (((level) <= GST_LEVEL_MAX) && ((level) <= _gst_debug_min))) { \
    GPtrArray *_gst_amf_objs = (objects); \
    guint _gst_amf_i; \
    for (_gst_amf_i = 0; _gst_amf_i < _gst_amf_objs->len; _gst_amf_i++) { \
      gst_debug_log ((cat), (level), __FILE__, GST_FUNCTION, __LINE__, \
          (GObject *) g_ptr_array_index (_gst_amf_objs, _gst_amf_i), \
          __VA_ARGS__); \
    } \
  } \
} G_STMT_END

#define GST_LEVEL_OBJECT_ARRAY_LOG(level,objects,...) \
    GST_CAT_LEVEL_LOG_ARRAY (GST_CAT_DEFAULT, level, objects, __VA_ARGS__)

#define GST_ERROR_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_ERROR, objects, __VA_ARGS__)
#define GST_WARNING_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_WARNING, objects, __VA_ARGS__)
#define GST_FIXME_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_FIXME, objects, __VA_ARGS__)
#define GST_INFO_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_INFO, objects, __VA_ARGS__)
#define GST_DEBUG_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_DEBUG, objects, __VA_ARGS__)
#define GST_LOG_OBJECT_ARRAY(objects,...) \
    GST_LEVEL_OBJECT_ARRAY_LOG (GST_LEVEL_LOG, objects, __VA_ARGS__)

#else

#define GST_CAT_LEVEL_LOG_ARRAY(cat,level,objects,...) G_STMT_START { } G_STMT_END

#define GST_LEVEL_OBJECT_ARRAY_LOG(level,objects,...) G_STMT_START { } G_STMT_END

#define GST_ERROR_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END
#define GST_WARNING_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END
#define GST_FIXME_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END
#define GST_INFO_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END
#define GST_DEBUG_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END
#define GST_LOG_OBJECT_ARRAY(objects,...) G_STMT_START { } G_STMT_END

#endif

G_END_DECLS

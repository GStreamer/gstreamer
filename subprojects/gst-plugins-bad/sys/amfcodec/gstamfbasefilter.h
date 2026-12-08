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

#include <gst/gst.h>
#include <gst/video/video.h>
#include <gst/base/gstbasetransform.h>
#include <components/Component.h>
#include <core/Context.h>
#include <core/Surface.h>
#include "gstamfutils.h"
#ifdef G_OS_WIN32
#include <gst/d3d11/gstd3d11.h>
#ifdef HAVE_GST_D3D12
#include <gst/d3d12/gstd3d12.h>
#endif
#endif
#ifdef HAVE_GST_VULKAN
#include <gst/vulkan/vulkan.h>
#endif

G_BEGIN_DECLS

#define GST_TYPE_AMF_BASE_FILTER            (gst_amf_base_filter_get_type())
#define GST_AMF_BASE_FILTER(obj)            (G_TYPE_CHECK_INSTANCE_CAST((obj), GST_TYPE_AMF_BASE_FILTER, GstAmfBaseFilter))
#define GST_AMF_BASE_FILTER_CLASS(klass)    (G_TYPE_CHECK_CLASS_CAST((klass), GST_TYPE_AMF_BASE_FILTER, GstAmfBaseFilterClass))
#define GST_IS_AMF_BASE_FILTER(obj)         (G_TYPE_CHECK_INSTANCE_TYPE((obj), GST_TYPE_AMF_BASE_FILTER))
#define GST_IS_AMF_BASE_FILTER_CLASS(klass) (G_TYPE_CHECK_CLASS_TYPE((klass), GST_TYPE_AMF_BASE_FILTER))
#define GST_AMF_BASE_FILTER_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS((obj), GST_TYPE_AMF_BASE_FILTER, GstAmfBaseFilterClass))
#define GST_AMF_BASE_FILTER_CAST(obj)       ((GstAmfBaseFilter *)(obj))

typedef struct _GstAmfBaseFilter GstAmfBaseFilter;
typedef struct _GstAmfBaseFilterClass GstAmfBaseFilterClass;
typedef struct _GstAmfBaseFilterPrivate GstAmfBaseFilterPrivate;

/**
 * GstAmfBaseFilter:
 *
 * Abstract base class for AMF VPP-style filter elements (color
 * converter, HQ scaler...). It owns the AMF context and the
 * AMFComponent and implements the GstBaseTransform vmethods that are
 * common to every AMF post-processor.
 *
 * Since: 1.30
 */
struct _GstAmfBaseFilter
{
  GstBaseTransform parent;

  /* Negotiated input/output info, filled in set_caps() before the
   * subclass sees configure_component(). Subclasses can read these. */
  GstVideoInfo in_info;
  GstVideoInfo out_info;

  GstAmfBaseFilterPrivate *priv;
};

/**
 * GstAmfBaseFilterClass:
 * @get_component_id: returns the wide-string AMF component name to
 *   instantiate (e.g. AMFVideoConverter, AMFHQScaler).
 * @configure_component: called after the AMFComponent has been
 *   created (but before Init()) so that the subclass can apply its
 *   component-specific properties.
 * @validate_caps: optional; called after caps have been parsed so
 *   the subclass can refuse a particular configuration (e.g. the HQ
 *   scaler refuses downscaling).
 */
struct _GstAmfBaseFilterClass
{
  GstBaseTransformClass parent_class;

  const wchar_t *(*get_component_id)        (GstAmfBaseFilter * self);

  gboolean       (*configure_component)     (GstAmfBaseFilter * self,
                                             amf::AMFComponent * comp,
                                             const GstVideoInfo * in_info,
                                             const GstVideoInfo * out_info);

  gboolean       (*validate_caps)           (GstAmfBaseFilter * self,
                                             const GstVideoInfo * in_info,
                                             const GstVideoInfo * out_info);
};

GType gst_amf_base_filter_get_type (void);

void  gst_amf_base_filter_set_subclass_data (GstAmfBaseFilter * filter,
                                             gint64 adapter_luid,
                                             guint device_index);

amf::AMFContext * gst_amf_base_filter_get_context (GstAmfBaseFilter * filter);

#ifdef G_OS_WIN32
GstD3D11Device * gst_amf_base_filter_get_d3d11_device (GstAmfBaseFilter * filter);

#ifdef HAVE_GST_D3D12
GstD3D12Device * gst_amf_base_filter_get_d3d12_device (GstAmfBaseFilter * filter);
#endif
#endif /* G_OS_WIN32 */

#ifdef HAVE_GST_VULKAN
GstVulkanDevice * gst_amf_base_filter_get_vulkan_device (GstAmfBaseFilter * filter);
#endif

GstAmfApi gst_amf_base_filter_get_api (GstAmfBaseFilter * filter);

GstAmfApi gst_amf_base_filter_get_configured_api (GstAmfBaseFilter * filter);

void gst_amf_base_filter_lock (GstAmfBaseFilter * filter);

void gst_amf_base_filter_unlock (GstAmfBaseFilter * filter);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(GstAmfBaseFilter, gst_object_unref)

G_END_DECLS

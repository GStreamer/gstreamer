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

#pragma once

#include "gstcudabasetransform.h"

G_BEGIN_DECLS

#define GST_TYPE_CUDA_OVERLAY_COMPOSITOR (gst_cuda_overlay_compositor_get_type ())
G_DECLARE_FINAL_TYPE (GstCudaOverlayCompositor, gst_cuda_overlay_compositor, GST, CUDA_OVERLAY_COMPOSITOR,
    GstCudaBaseTransform)

G_END_DECLS

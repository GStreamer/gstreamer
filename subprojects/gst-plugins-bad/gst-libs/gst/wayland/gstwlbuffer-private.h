/* GStreamer Wayland Library
 *
 * Copyright (C) 2026 Collabora Ltd.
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
 * License along with this library; if not, write to the Free
 * Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 */

#pragma once

#include <gst/wayland/wayland.h>
#include <gst/video/video.h>

G_BEGIN_DECLS

#define GST_TYPE_WL_BUFFER gst_wl_buffer_get_type ()

G_DECLARE_FINAL_TYPE (GstWlBuffer, gst_wl_buffer, GST, WL_BUFFER, GstObject);

struct _GstWlBuffer
{
  GstObject parent_instance;
};

GstWlBuffer * gst_buffer_add_wl_buffer (GstBuffer * gstbuffer,
    struct wl_buffer * wlbuffer, GstWlWindow * window);

GstWlBuffer * gst_buffer_get_wl_buffer (GstWlWindow * window, GstBuffer * gstbuffer);

void gst_wl_buffer_attach (GstWlBuffer * self, struct wl_surface *surface);

void gst_wl_buffer_detach (GstWlBuffer * self);

GstVideoMeta * gst_wl_buffer_get_video_meta (GstWlBuffer * self);

GstVideoCropMeta * gst_wl_buffer_get_video_crop_meta (GstWlBuffer * self);

G_END_DECLS

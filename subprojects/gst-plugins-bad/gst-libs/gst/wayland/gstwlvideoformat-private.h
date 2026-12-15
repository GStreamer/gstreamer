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

#include <gst/wayland/gstwlvideoformat.h>

G_BEGIN_DECLS

void gst_wl_videoformat_init_once (void);

enum wl_shm_format gst_video_format_to_wl_shm_format (GstVideoFormat format);

guint32 gst_video_format_to_wl_dmabuf_format (GstVideoFormat format);

GstVideoFormat gst_wl_shm_format_to_video_format (enum wl_shm_format wl_format);

GstVideoFormat gst_wl_dmabuf_format_to_video_format (guint wl_format);

const gchar *gst_wl_shm_format_to_string (enum wl_shm_format wl_format);

G_END_DECLS

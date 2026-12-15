/* GStreamer Wayland Library
 *
 * Copyright (C) 2011 Intel Corporation
 * Copyright (C) 2011 Sreerenj Balachandran <sreerenj.balachandran@intel.com>
 * Copyright (C) 2012 Wim Taymans <wim.taymans@gmail.com>
 * Copyright (C) 2014 Collabora Ltd.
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

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <wayland-client.h>
#include "gstwlvideoformat.h"
#include "gstwlvideoformat-private.h"

#include <drm_fourcc.h>

#define GST_CAT_DEFAULT gst_wl_videoformat_debug
GST_DEBUG_CATEGORY_STATIC (GST_CAT_DEFAULT);

/*
 * gst_wl_videoformat_init_once:
 *
 * Initialize the "wl_videoformat" debug category. Safe to call more
 * than once; the category is initialized only on the first call.
 *
 * Since: 1.30
 */
void
gst_wl_videoformat_init_once (void)
{
  static gsize _init = 0;

  if (g_once_init_enter (&_init)) {
    GST_DEBUG_CATEGORY_INIT (gst_wl_videoformat_debug, "wl_videoformat", 0,
        "wl_videoformat library");

    g_once_init_leave (&_init, 1);
  }
}

/*
 * gst_video_format_to_wl_shm_format:
 * @format: a #GstVideoFormat
 *
 * Convert a GStreamer video format to the corresponding #wl_shm_format.
 * Only linear formats that have a wl_shm equivalent are converted.
 *
 * Returns: The corresponding #wl_shm_format, or (enum wl_shm_format) -1
 *     when @format cannot be represented as a wl_shm format
 *
 * Since: 1.30
 */
enum wl_shm_format
gst_video_format_to_wl_shm_format (GstVideoFormat format)
{
  guint32 drm_format;
  guint64 modifier;

  drm_format = gst_video_dma_drm_format_from_gst_format (format, &modifier);

  if (drm_format == DRM_FORMAT_INVALID || modifier != DRM_FORMAT_MOD_LINEAR) {
    GST_WARNING ("wayland shm video format not found");
    return -1;
  }

  if (drm_format == DRM_FORMAT_XRGB8888)
    drm_format = WL_SHM_FORMAT_XRGB8888;
  else if (drm_format == DRM_FORMAT_ARGB8888)
    drm_format = WL_SHM_FORMAT_ARGB8888;

  return drm_format;
}

/*
 * gst_video_format_to_wl_dmabuf_format:
 * @format: a #GstVideoFormat
 *
 * Convert a GStreamer video format to the corresponding DRM fourcc
 * format code used with the linux-dmabuf protocol. Only linear formats
 * are converted.
 *
 * Returns: The DRM fourcc format code for @format, or
 *     %DRM_FORMAT_INVALID when @format has no linear DRM equivalent
 *
 * Since: 1.30
 */
guint32
gst_video_format_to_wl_dmabuf_format (GstVideoFormat format)
{
  guint32 drm_format;
  guint64 modifier;

  drm_format = gst_video_dma_drm_format_from_gst_format (format, &modifier);

  if (drm_format == DRM_FORMAT_INVALID || modifier != DRM_FORMAT_MOD_LINEAR) {
    GST_WARNING ("wayland dmabuf video format not found");
    return DRM_FORMAT_INVALID;
  }

  return drm_format;
}

/*
 * gst_wl_shm_format_to_video_format:
 * @wl_format: a #wl_shm_format
 *
 * Convert a #wl_shm_format to the corresponding #GstVideoFormat.
 *
 * Returns: The corresponding #GstVideoFormat, or %GST_VIDEO_FORMAT_UNKNOWN
 *     when @wl_format has no GStreamer equivalent
 *
 * Since: 1.30
 */
GstVideoFormat
gst_wl_shm_format_to_video_format (enum wl_shm_format wl_format)
{
  if (wl_format == WL_SHM_FORMAT_XRGB8888)
    wl_format = DRM_FORMAT_XRGB8888;
  else if (wl_format == WL_SHM_FORMAT_ARGB8888)
    wl_format = DRM_FORMAT_ARGB8888;

  return gst_wl_dmabuf_format_to_video_format (wl_format);
}

/*
 * gst_wl_dmabuf_format_to_video_format:
 * @wl_format: a DRM fourcc format code
 *
 * Convert a DRM fourcc format code to the corresponding #GstVideoFormat,
 * assuming a linear modifier.
 *
 * Returns: The corresponding #GstVideoFormat, or %GST_VIDEO_FORMAT_UNKNOWN
 *     when @wl_format has no GStreamer equivalent
 *
 * Since: 1.30
 */
GstVideoFormat
gst_wl_dmabuf_format_to_video_format (guint wl_format)
{
  return gst_video_dma_drm_format_to_gst_format (wl_format,
      DRM_FORMAT_MOD_LINEAR);
}

/*
 * gst_wl_shm_format_to_string:
 * @wl_format: a #wl_shm_format
 *
 * Get the string representation of a #wl_shm_format, using the
 * corresponding GStreamer video format name.
 *
 * Returns: (transfer none): A string representing @wl_format
 *
 * Since: 1.30
 */
const gchar *
gst_wl_shm_format_to_string (enum wl_shm_format wl_format)
{
  return gst_video_format_to_string
      (gst_wl_shm_format_to_video_format (wl_format));
}

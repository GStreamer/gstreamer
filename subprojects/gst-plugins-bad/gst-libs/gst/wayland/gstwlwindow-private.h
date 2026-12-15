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

#include <gst/wayland/gstwldisplay.h>
#include <gst/wayland/gstwlwindow.h>

G_BEGIN_DECLS

GstWlWindow *gst_wl_window_new_toplevel (GstWlDisplay * display,
        const GstVideoInfo * info, gboolean fullscreen);

GstWlDisplay *gst_wl_window_get_display (GstWlWindow * self);

struct wl_surface *gst_wl_window_get_wl_surface (GstWlWindow * self);

void gst_wl_window_register_buffer (GstWlWindow * self, gpointer gstmem,
    gpointer wlbuffer);

void gst_wl_window_unregister_buffer (GstWlWindow * self, gpointer gstmem);

gpointer gst_wl_window_lookup_buffer (GstWlWindow * self, gpointer gstmem);

G_END_DECLS

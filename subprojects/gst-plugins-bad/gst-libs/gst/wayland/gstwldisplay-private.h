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
#include "gstwloutput-private.h"

G_BEGIN_DECLS

void gst_wl_display_sync_store (GstWlDisplay * self,
    struct wl_callback ** callback,
    const struct wl_callback_listener * listener, gpointer data);

void gst_wl_display_object_destroy (GstWlDisplay * self, gpointer *object, GDestroyNotify destroy_func);

void gst_wl_display_callback_destroy (GstWlDisplay * self, struct wl_callback ** callback);

struct wl_display *gst_wl_display_get_display (GstWlDisplay * self);

struct wl_event_queue *gst_wl_display_get_event_queue (GstWlDisplay * self);

struct wl_compositor *gst_wl_display_get_compositor (GstWlDisplay * self);

struct wl_subcompositor *gst_wl_display_get_subcompositor (GstWlDisplay * self);

struct xdg_wm_base *gst_wl_display_get_xdg_wm_base (GstWlDisplay * self);

struct zwp_fullscreen_shell_v1 *gst_wl_display_get_fullscreen_shell_v1 (GstWlDisplay * self);

struct wp_viewporter *gst_wl_display_get_viewporter (GstWlDisplay * self);

struct wl_shm *gst_wl_display_get_shm (GstWlDisplay * self);

struct zwp_linux_dmabuf_v1 *gst_wl_display_get_dmabuf_v1 (GstWlDisplay * self);

struct wp_single_pixel_buffer_manager_v1 *gst_wl_display_get_single_pixel_buffer_manager_v1 (GstWlDisplay * self);

struct wp_color_manager_v1 *gst_wl_display_get_color_manager_v1 (GstWlDisplay * self);

struct wp_color_representation_manager_v1 *gst_wl_display_get_color_representation_manager_v1 (GstWlDisplay * self);

GstWlOutput *gst_wl_display_get_output_by_name (GstWlDisplay * self, const gchar * output_name);

gboolean gst_wl_display_is_color_parametric_creator_supported (GstWlDisplay * self);

gboolean gst_wl_display_is_color_mastering_display_supported (GstWlDisplay * self);

gboolean gst_wl_display_is_color_transfer_function_supported (GstWlDisplay * self, uint32_t transfer_function);

gboolean gst_wl_display_are_color_primaries_supported (GstWlDisplay * self, uint32_t primaries);

gboolean gst_wl_display_is_color_alpha_mode_supported (GstWlDisplay * self, uint32_t alpha_mode);

gboolean gst_wl_display_are_color_coefficients_supported (GstWlDisplay * self, uint32_t coefficients, uint32_t range);

G_END_DECLS

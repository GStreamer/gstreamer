/* GStreamer Wayland Library
 *
 * Copyright (C) 2022 Vivienne Watermeier.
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
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 */

#pragma once

#include <gst/gst.h>
#include <gst/video/navigation.h>
#include <wayland-client.h>

G_BEGIN_DECLS

#define GST_TYPE_WL_SEAT (gst_wl_seat_get_type ())

G_DECLARE_FINAL_TYPE (GstWlSeat, gst_wl_seat, GST, WL_SEAT, GstObject)

GstWlSeat * gst_wl_seat_new (struct wl_seat * seat);

void gst_wl_seat_set_interface (GstWlSeat * self, GstNavigation * navigation);

G_END_DECLS

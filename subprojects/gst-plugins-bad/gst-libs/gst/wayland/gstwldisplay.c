/* GStreamer Wayland Library
 *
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

#include "gstwldisplay.h"
#include "gstwldisplay-private.h"
#include "gstwllinuxdmabuf-private.h"
#include "gstwloutput-private.h"
#include "gstwlseat.h"
#include "gstwlshmallocator-private.h"

#include "color-management-v1-client-protocol.h"
#include "color-representation-v1-client-protocol.h"
#include "fullscreen-shell-unstable-v1-client-protocol.h"
#include "linux-dmabuf-unstable-v1-client-protocol.h"
#include "single-pixel-buffer-v1-client-protocol.h"
#include "viewporter-client-protocol.h"
#include "xdg-shell-client-protocol.h"

#include <errno.h>
#include <drm_fourcc.h>

#define GST_CAT_DEFAULT gst_wl_display_debug
GST_DEBUG_CATEGORY_STATIC (GST_CAT_DEFAULT);

typedef struct _GstWlDisplayPrivate
{
  /* public objects */
  struct wl_display *display;
  struct wl_display *display_wrapper;
  struct wl_event_queue *queue;

  /* globals */
  struct wl_registry *registry;
  struct wl_compositor *compositor;
  struct wl_subcompositor *subcompositor;
  struct xdg_wm_base *xdg_wm_base;
  struct zwp_fullscreen_shell_v1 *fullscreen_shell;
  struct wp_single_pixel_buffer_manager_v1 *single_pixel_buffer;
  struct wl_shm *shm;
  struct wp_viewporter *viewporter;
  struct zwp_linux_dmabuf_v1 *dmabuf;
  struct wp_color_manager_v1 *color;
  struct wp_color_representation_manager_v1 *color_representation;
  GstWlSeat *seat;

  GArray *shm_formats;
  GArray *dmabuf_formats;
  GArray *dmabuf_modifiers;

  gboolean color_parametric_creator_supported;
  gboolean color_mastering_display_supported;
  GArray *color_transfer_functions;
  GArray *color_primaries;
  GArray *color_alpha_modes;
  GArray *color_coefficients;
  GArray *color_coefficients_range;

  GMutex outputs_mutex;
  GHashTable *outputs;

  /* private */
  gboolean own_display;
  GThread *thread;
  GstPoll *wl_fd_poll;
  GHashTable *pending_outputs;

  GRecMutex sync_mutex;
} GstWlDisplayPrivate;

G_DEFINE_TYPE_WITH_CODE (GstWlDisplay, gst_wl_display, GST_TYPE_OBJECT,
    G_ADD_PRIVATE (GstWlDisplay)
    GST_DEBUG_CATEGORY_INIT (gst_wl_display_debug,
        "wldisplay", 0, "wldisplay library");
    );

static void gst_wl_display_finalize (GObject * gobject);

static void
gst_wl_display_class_init (GstWlDisplayClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  gobject_class->finalize = gst_wl_display_finalize;
}

static void
gst_wl_display_init (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  priv->shm_formats = g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->dmabuf_formats = g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->dmabuf_modifiers = g_array_new (FALSE, FALSE, sizeof (guint64));
  priv->color_transfer_functions =
      g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->color_primaries = g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->color_coefficients = g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->color_coefficients_range =
      g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->color_alpha_modes = g_array_new (FALSE, FALSE, sizeof (uint32_t));
  priv->wl_fd_poll = gst_poll_new (TRUE);
  g_rec_mutex_init (&priv->sync_mutex);

  g_mutex_init (&priv->outputs_mutex);
  priv->outputs = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
      (GDestroyNotify) g_object_unref);
  priv->pending_outputs = g_hash_table_new_full (NULL, NULL, NULL,
      (GDestroyNotify) g_object_unref);

  gst_wl_linux_dmabuf_init_once ();
  gst_wl_shm_init_once ();
  gst_shm_allocator_init_once ();
  gst_wl_videoformat_init_once ();
}

static void
gst_wl_display_finalize (GObject * gobject)
{
  GstWlDisplay *self = GST_WL_DISPLAY (gobject);
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  gst_poll_set_flushing (priv->wl_fd_poll, TRUE);
  if (priv->thread)
    g_thread_join (priv->thread);

  g_array_unref (priv->shm_formats);
  g_array_unref (priv->dmabuf_formats);
  g_array_unref (priv->dmabuf_modifiers);

  g_array_unref (priv->color_transfer_functions);
  g_array_unref (priv->color_primaries);
  g_array_unref (priv->color_alpha_modes);
  g_array_unref (priv->color_coefficients);
  g_array_unref (priv->color_coefficients_range);

  gst_poll_free (priv->wl_fd_poll);
  g_rec_mutex_clear (&priv->sync_mutex);

  g_mutex_clear (&priv->outputs_mutex);
  g_hash_table_unref (priv->outputs);
  g_hash_table_unref (priv->pending_outputs);

  if (priv->color)
    wp_color_manager_v1_destroy (priv->color);

  if (priv->color_representation)
    wp_color_representation_manager_v1_destroy (priv->color_representation);

  if (priv->seat) {
    g_object_unref (priv->seat);
    priv->seat = NULL;
  }

  if (priv->viewporter)
    wp_viewporter_destroy (priv->viewporter);

  if (priv->shm)
    wl_shm_destroy (priv->shm);

  if (priv->dmabuf)
    zwp_linux_dmabuf_v1_destroy (priv->dmabuf);

  if (priv->xdg_wm_base)
    xdg_wm_base_destroy (priv->xdg_wm_base);

  if (priv->fullscreen_shell)
    zwp_fullscreen_shell_v1_release (priv->fullscreen_shell);

  if (priv->single_pixel_buffer)
    wp_single_pixel_buffer_manager_v1_destroy (priv->single_pixel_buffer);

  if (priv->compositor)
    wl_compositor_destroy (priv->compositor);

  if (priv->subcompositor)
    wl_subcompositor_destroy (priv->subcompositor);

  if (priv->registry)
    wl_registry_destroy (priv->registry);

  if (priv->display_wrapper)
    wl_proxy_wrapper_destroy (priv->display_wrapper);

  if (priv->queue)
    wl_event_queue_destroy (priv->queue);

  if (priv->own_display) {
    wl_display_flush (priv->display);
    wl_display_disconnect (priv->display);
  }

  G_OBJECT_CLASS (gst_wl_display_parent_class)->finalize (gobject);
}

static void
shm_format (void *data, struct wl_shm *wl_shm, uint32_t format)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  g_array_append_val (priv->shm_formats, format);
}

static const struct wl_shm_listener shm_listener = {
  shm_format
};

static void
dmabuf_format (void *data, struct zwp_linux_dmabuf_v1 *zwp_linux_dmabuf,
    uint32_t format)
{
}

static void
dmabuf_modifier (void *data, struct zwp_linux_dmabuf_v1 *zwp_linux_dmabuf,
    uint32_t format, uint32_t modifier_hi, uint32_t modifier_lo)
{
  GstWlDisplay *self = data;
  guint64 modifier = (guint64) modifier_hi << 32 | modifier_lo;
  GstVideoFormat gst_format = gst_wl_dmabuf_format_to_video_format (format);
  static uint32_t last_format = 0;

  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  /*
   * Ignore unsupported formats along with implicit modifiers. Implicit
   * modifiers have been source of garbled output for many many years and it
   * was decided that we prefer disabling zero-copy over risking a bad output.
   */
  if (format == DRM_FORMAT_INVALID || modifier == DRM_FORMAT_MOD_INVALID)
    return;

  if (last_format == 0) {
    GST_INFO ("===== All DMA Formats With Modifiers =====");
    GST_INFO ("| Gst Format   | DRM Format              |");
  }

  if (last_format != format) {
    GST_INFO ("|-----------------------------------------");
    last_format = format;
  }

  GST_INFO ("| %-12s | %-23s |",
      (modifier == 0) ? gst_video_format_to_string (gst_format) : "",
      gst_video_dma_drm_fourcc_to_string (format, modifier));

  g_array_append_val (priv->dmabuf_formats, format);
  g_array_append_val (priv->dmabuf_modifiers, modifier);
}

static const struct zwp_linux_dmabuf_v1_listener dmabuf_listener = {
  dmabuf_format,
  dmabuf_modifier,
};

static void
color_supported_intent (void *data,
    struct wp_color_manager_v1 *wp_color_manager_v1, uint32_t render_intent)
{
}

static void
color_supported_feature (void *data,
    struct wp_color_manager_v1 *wp_color_manager_v1, uint32_t feature)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  switch (feature) {
    case WP_COLOR_MANAGER_V1_FEATURE_PARAMETRIC:
      GST_INFO_OBJECT (self, "New_parametric_creator supported");
      priv->color_parametric_creator_supported = TRUE;
      break;
    case WP_COLOR_MANAGER_V1_FEATURE_SET_MASTERING_DISPLAY_PRIMARIES:
      GST_INFO_OBJECT (self, "Mastering Display supported");
      priv->color_mastering_display_supported = TRUE;
      break;
    default:
      break;
  }
}

static void
color_supported_tf_named (void *data,
    struct wp_color_manager_v1 *wp_color_manager_v1, uint32_t tf)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  GST_INFO_OBJECT (self, "Supported transfer function 0x%x", tf);
  g_array_append_val (priv->color_transfer_functions, tf);
}

static void
color_supported_primaries_named (void *data,
    struct wp_color_manager_v1 *wp_color_manager_v1, uint32_t primaries)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  GST_INFO_OBJECT (self, "Supported primaries: 0x%x", primaries);
  g_array_append_val (priv->color_primaries, primaries);
}

static void
color_done (void *data, struct wp_color_manager_v1 *wp_color_manager_v1)
{
}

static const struct wp_color_manager_v1_listener color_listener = {
  .supported_intent = color_supported_intent,
  .supported_feature = color_supported_feature,
  .supported_tf_named = color_supported_tf_named,
  .supported_primaries_named = color_supported_primaries_named,
  .done = color_done,
};

static void
color_representation_supported_alpha_mode (void *data,
    struct wp_color_representation_manager_v1
    *wp_color_representation_manager_v1, uint32_t alpha_mode)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  GST_INFO_OBJECT (self, "Supported alpha mode: 0x%x", alpha_mode);
  g_array_append_val (priv->color_alpha_modes, alpha_mode);
}

static void
color_representation_supported_coefficients_and_ranges (void *data,
    struct wp_color_representation_manager_v1
    *wp_color_representation_manager_v1, uint32_t coefficients, uint32_t range)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  GST_INFO_OBJECT (self, "Supported coefficients and range: 0x%x/0x%x",
      coefficients, range);
  g_array_append_val (priv->color_coefficients, coefficients);
  g_array_append_val (priv->color_coefficients_range, range);
}

static void
color_representation_done (void *data, struct wp_color_representation_manager_v1
    *wp_color_representation_manager_v1)
{
}

static const struct wp_color_representation_manager_v1_listener
    color_representation_listener = {
  .supported_alpha_mode = color_representation_supported_alpha_mode,
  .supported_coefficients_and_ranges =
      color_representation_supported_coefficients_and_ranges,
  .done = color_representation_done,
};

static void
output_geometry (void *data, struct wl_output *wl_output,
    int32_t x, int32_t y, int32_t physical_width, int32_t physical_height,
    int32_t subpixel, const char *make, const char *model, int32_t transform)
{
  GstWlOutput *output = GST_WL_OUTPUT (data);
  gst_wl_output_set_geometry (output, x, y, physical_width, physical_height,
      subpixel, make, model, transform);
}

static void
output_mode (void *data, struct wl_output *wl_output,
    uint32_t flags, int32_t width, int32_t height, int32_t refresh)
{
  GstWlOutput *output = GST_WL_OUTPUT (data);
  gst_wl_output_set_mode (output, flags, width, height, refresh);
}

static void
output_scale (void *data, struct wl_output *wl_output, int32_t factor)
{
  GstWlOutput *output = GST_WL_OUTPUT (data);
  gst_wl_output_set_scale (output, factor);
}

static void
output_name (void *data, struct wl_output *wl_output, const char *name)
{
  GstWlOutput *output = GST_WL_OUTPUT (data);
  gst_wl_output_set_name (output, name);
}

static void
output_description (void *data, struct wl_output *wl_output,
    const char *description)
{
  GstWlOutput *output = GST_WL_OUTPUT (data);
  gst_wl_output_set_description (output, description);
}

static void
output_done (void *data, struct wl_output *wl_output)
{
  GstWlOutput *shared_output = GST_WL_OUTPUT (data);
  GstWlDisplay *self = g_object_get_data (G_OBJECT (shared_output), "display");
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GstWlOutput *output = gst_wl_output_clone (shared_output);
  const gchar *name = gst_wl_output_get_name (output);

  GST_INFO ("Adding output %s (%p):", name, wl_output);
  GST_INFO ("  Make:       %s", gst_wl_output_get_make (output));
  GST_INFO ("  Model:      %s", gst_wl_output_get_model (output));

#define ARGS(r) (r) /1000 , (r) % 1000
  GST_INFO ("  Mode:       %ix%i px %i.%ifps flags %x",
      gst_wl_output_get_width (output), gst_wl_output_get_height (output),
      ARGS (gst_wl_output_get_refresh (output)),
      gst_wl_output_get_mode_flags (output));
#undef ARGS

  GST_INFO ("  Geometry:   %i,%i %ix%i mm scale %i",
      gst_wl_output_get_x (output), gst_wl_output_get_y (output),
      gst_wl_output_get_physical_width (output),
      gst_wl_output_get_physical_height (output),
      gst_wl_output_get_scale (output));
  GST_INFO ("  Subpixel    %i", gst_wl_output_get_subpixel (output));
  GST_INFO ("  Transform:  %i", gst_wl_output_get_transform (output));
  GST_INFO ("---");

  if (!name) {
    GST_WARNING ("Compositor has provided an unnamed output, releasing it.");
    g_object_unref (output);
    return;
  }

  g_mutex_lock (&priv->outputs_mutex);
  g_hash_table_replace (priv->outputs, g_strdup (name), output);
  g_mutex_unlock (&priv->outputs_mutex);
}

static const struct wl_output_listener output_listener = {
  output_geometry,
  output_mode,
  output_done,
  output_scale,
  output_name,
  output_description,
};

/**
 * gst_wl_display_check_format_for_shm:
 * @self: a #GstWlDisplay
 * @video_info: a #GstVideoInfo describing the video format
 *
 * Check whether the format described by @video_info is supported as a
 * wl_shm format by the compositor.
 *
 * Returns: %TRUE if the format is supported by the compositor, %FALSE otherwise
 *
 * Since: 1.30
 */
gboolean
gst_wl_display_check_format_for_shm (GstWlDisplay * self,
    const GstVideoInfo * video_info)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GstVideoFormat format = GST_VIDEO_INFO_FORMAT (video_info);
  enum wl_shm_format shm_fmt;
  GArray *formats;
  guint i;

  shm_fmt = gst_video_format_to_wl_shm_format (format);
  if (shm_fmt == (enum wl_shm_format) -1)
    return FALSE;

  formats = priv->shm_formats;
  for (i = 0; i < formats->len; i++) {
    if (g_array_index (formats, uint32_t, i) == shm_fmt)
      return TRUE;
  }

  return FALSE;
}

/**
 * gst_wl_display_check_format_for_dmabuf:
 * @self: a #GstWlDisplay
 * @drm_info: a #GstVideoInfoDmaDrm describing the video format
 *
 * Check whether the format described by @drm_info is supported as a
 * linux-dmabuf format by the compositor.
 *
 * Returns: %TRUE if the format is supported by the compositor, %FALSE otherwise
 *
 * Since: 1.30
 */
gboolean
gst_wl_display_check_format_for_dmabuf (GstWlDisplay * self,
    const GstVideoInfoDmaDrm * drm_info)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  guint64 modifier = drm_info->drm_modifier;
  guint fourcc = drm_info->drm_fourcc;
  GArray *formats, *modifiers;
  guint i;

  if (!priv->dmabuf)
    return FALSE;

  formats = priv->dmabuf_formats;
  modifiers = priv->dmabuf_modifiers;
  for (i = 0; i < formats->len; i++) {
    if (g_array_index (formats, uint32_t, i) == fourcc) {
      if (g_array_index (modifiers, guint64, i) == modifier) {
        return TRUE;
      }
    }
  }

  return FALSE;
}

static void
handle_xdg_wm_base_ping (void *user_data, struct xdg_wm_base *xdg_wm_base,
    uint32_t serial)
{
  xdg_wm_base_pong (xdg_wm_base, serial);
}

static const struct xdg_wm_base_listener xdg_wm_base_listener = {
  handle_xdg_wm_base_ping
};

static void
registry_handle_global (void *data, struct wl_registry *registry,
    uint32_t id, const char *interface, uint32_t version)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  if (g_strcmp0 (interface, "wl_compositor") == 0) {
    priv->compositor = wl_registry_bind (registry, id, &wl_compositor_interface,
        MIN (version, 4));
  } else if (g_strcmp0 (interface, "wl_subcompositor") == 0) {
    priv->subcompositor =
        wl_registry_bind (registry, id, &wl_subcompositor_interface, 1);
  } else if (g_strcmp0 (interface, "xdg_wm_base") == 0) {
    priv->xdg_wm_base =
        wl_registry_bind (registry, id, &xdg_wm_base_interface, 1);
    xdg_wm_base_add_listener (priv->xdg_wm_base, &xdg_wm_base_listener, self);
  } else if (g_strcmp0 (interface, "zwp_fullscreen_shell_v1") == 0) {
    priv->fullscreen_shell = wl_registry_bind (registry, id,
        &zwp_fullscreen_shell_v1_interface, 1);
  } else if (g_strcmp0 (interface, "wl_shm") == 0) {
    priv->shm = wl_registry_bind (registry, id, &wl_shm_interface, 1);
    wl_shm_add_listener (priv->shm, &shm_listener, self);
  } else if (g_strcmp0 (interface, "wp_viewporter") == 0) {
    priv->viewporter =
        wl_registry_bind (registry, id, &wp_viewporter_interface, 1);
  } else if (g_strcmp0 (interface, "zwp_linux_dmabuf_v1") == 0) {
    priv->dmabuf =
        wl_registry_bind (registry, id, &zwp_linux_dmabuf_v1_interface, 3);
    zwp_linux_dmabuf_v1_add_listener (priv->dmabuf, &dmabuf_listener, self);
  } else if (g_strcmp0 (interface, "wp_single_pixel_buffer_manager_v1") == 0) {
    priv->single_pixel_buffer =
        wl_registry_bind (registry, id,
        &wp_single_pixel_buffer_manager_v1_interface, 1);
  } else if (g_strcmp0 (interface, wp_color_manager_v1_interface.name) == 0) {
    priv->color = wl_registry_bind (registry, id,
        &wp_color_manager_v1_interface, 1);
    wp_color_manager_v1_add_listener (priv->color, &color_listener, self);
  } else if (g_strcmp0 (interface,
          wp_color_representation_manager_v1_interface.name) == 0) {
    priv->color_representation =
        wl_registry_bind (registry, id,
        &wp_color_representation_manager_v1_interface, 1);
    wp_color_representation_manager_v1_add_listener (priv->color_representation,
        &color_representation_listener, self);
  } else if (g_strcmp0 (interface, "wl_seat") == 0) {
    struct wl_seat *seat;
    if (!priv->seat) {
      seat = wl_registry_bind (registry, id, &wl_seat_interface,
          MIN (version, 7));
      priv->seat = gst_wl_seat_new (seat);
    }
  } else if (g_strcmp0 (interface, "wl_output") == 0) {
    struct wl_output *wl_output =
        wl_registry_bind (registry, id, &wl_output_interface, MIN (version, 4));
    GstWlOutput *output = gst_wl_output_new (wl_output, id);
    g_object_set_data (G_OBJECT (output), "display", self);
    wl_output_add_listener (wl_output, &output_listener, output);
    g_hash_table_replace (priv->pending_outputs, GINT_TO_POINTER (id), output);
  }
}

static void
registry_handle_global_remove (void *data, struct wl_registry *registry,
    uint32_t name)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  g_mutex_lock (&priv->outputs_mutex);

  GHashTableIter iter;
  gpointer key, value;
  if (g_hash_table_remove (priv->pending_outputs, GINT_TO_POINTER (name))) {
    g_hash_table_iter_init (&iter, priv->outputs);
    while (g_hash_table_iter_next (&iter, &key, &value)) {
      GstWlOutput *output = value;

      if (gst_wl_output_get_id (output) == name) {
        g_hash_table_iter_remove (&iter);
        break;
      }
    }
  }

  g_mutex_unlock (&priv->outputs_mutex);
}

static const struct wl_registry_listener registry_listener = {
  registry_handle_global,
  registry_handle_global_remove
};

static gpointer
gst_wl_display_thread_run (gpointer data)
{
  GstWlDisplay *self = data;
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GstPollFD pollfd = GST_POLL_FD_INIT;

  pollfd.fd = wl_display_get_fd (priv->display);
  gst_poll_add_fd (priv->wl_fd_poll, &pollfd);
  gst_poll_fd_ctl_read (priv->wl_fd_poll, &pollfd, TRUE);

  /* main loop */
  while (1) {
    g_rec_mutex_lock (&priv->sync_mutex);
    while (wl_display_prepare_read_queue (priv->display, priv->queue) != 0) {
      if (wl_display_dispatch_queue_pending (priv->display, priv->queue) == -1) {
        g_rec_mutex_unlock (&priv->sync_mutex);
        goto error;
      }
    }
    g_rec_mutex_unlock (&priv->sync_mutex);
    wl_display_flush (priv->display);

    gint res;
    do {
      res = gst_poll_wait (priv->wl_fd_poll, GST_CLOCK_TIME_NONE);
    } while (res < 0 && errno == EINTR);

    if (res < 0) {
      gint last_errno = errno;

      wl_display_cancel_read (priv->display);

      if (last_errno == EBUSY)
        break;

      goto error;
    }

    if (wl_display_read_events (priv->display) == -1)
      goto error;

    g_rec_mutex_lock (&priv->sync_mutex);
    if (wl_display_dispatch_queue_pending (priv->display, priv->queue) == -1) {
      g_rec_mutex_unlock (&priv->sync_mutex);
      goto error;
    }
    g_rec_mutex_unlock (&priv->sync_mutex);
  }

  return NULL;

error:
  GST_ERROR ("Error communicating with the wayland server");
  return NULL;
}

/**
 * gst_wl_display_new:
 * @name: (nullable): The name of the Wayland display to connect to, or
 *     %NULL for the default display
 * @error: A #GError or %NULL
 *
 * Connect to a new Wayland display and wrap it into a new #GstWlDisplay.
 *
 * Returns: (transfer full) (nullable): A new #GstWlDisplay or %NULL on error
 *
 * Since: 1.30
 */
GstWlDisplay *
gst_wl_display_new (const gchar * name, GError ** error)
{
  struct wl_display *display;

  display = wl_display_connect (name);

  if (!display) {
    *error = g_error_new (g_quark_from_static_string ("GstWlDisplay"), 0,
        "Failed to connect to the wayland display '%s'",
        name ? name : "(default)");
    return NULL;
  } else {
    return gst_wl_display_new_existing (display, TRUE, error);
  }
}

/**
 * gst_wl_display_new_existing:
 * @display: (not nullable): a wl_display to wrap, must outlive the
 *     returned #GstWlDisplay unless @take_ownership is %TRUE
 * @take_ownership: %TRUE to take ownership of @display and destroy it
 *     when the #GstWlDisplay is finalized
 * @error: A #GError or %NULL
 *
 * Wrap an existing wl_display into a new #GstWlDisplay. Two roundtrips
 * are performed to discover the global objects; the compositor and
 * wl_shm globals are required. The event thread dispatching the display
 * events is started.
 *
 * Returns: (transfer full) (nullable): A new #GstWlDisplay or %NULL on error
 *
 * Since: 1.30
 */
GstWlDisplay *
gst_wl_display_new_existing (struct wl_display *display,
    gboolean take_ownership, GError ** error)
{
  GstWlDisplay *self;
  GstWlDisplayPrivate *priv;
  GError *err = NULL;
  gint i;

  g_return_val_if_fail (display != NULL, NULL);

  self = g_object_new (GST_TYPE_WL_DISPLAY, NULL);
  gst_object_ref_sink (self);
  priv = gst_wl_display_get_instance_private (self);
  priv->display = display;
  priv->display_wrapper = wl_proxy_create_wrapper (display);
  priv->own_display = take_ownership;

#ifdef HAVE_WL_EVENT_QUEUE_NAME
  priv->queue = wl_display_create_queue_with_name (priv->display,
      "GStreamer display queue");
#else
  priv->queue = wl_display_create_queue (priv->display);
#endif
  wl_proxy_set_queue ((struct wl_proxy *) priv->display_wrapper, priv->queue);
  priv->registry = wl_display_get_registry (priv->display_wrapper);
  wl_registry_add_listener (priv->registry, &registry_listener, self);

  /* we need exactly 2 roundtrips to discover global objects and their state */
  for (i = 0; i < 2; i++) {
    if (wl_display_roundtrip_queue (priv->display, priv->queue) < 0) {
      *error = g_error_new (g_quark_from_static_string ("GstWlDisplay"), 0,
          "Error communicating with the wayland display");
      gst_object_unref (self);
      return NULL;
    }
  }

  /* verify we got all the required interfaces */
#define VERIFY_INTERFACE_EXISTS(var, interface) \
  if (!priv->var) { \
    g_set_error (error, g_quark_from_static_string ("GstWlDisplay"), 0, \
        "Could not bind to " interface ". Either it is not implemented in " \
        "the compositor, or the implemented version doesn't match"); \
    gst_object_unref (self); \
    return NULL; \
  }

  VERIFY_INTERFACE_EXISTS (compositor, "wl_compositor");
  VERIFY_INTERFACE_EXISTS (subcompositor, "wl_subcompositor");
  VERIFY_INTERFACE_EXISTS (shm, "wl_shm");

#undef VERIFY_INTERFACE_EXISTS

  /* We make the viewporter optional even though it may cause bad display.
   * This is so one can test wayland display on older compositor or on
   * compositor that don't implement this extension. */
  if (!priv->viewporter) {
    g_warning ("Wayland compositor is missing the ability to scale, video "
        "display may not work properly.");
  }

  if (!priv->dmabuf) {
    g_warning ("Could not bind to zwp_linux_dmabuf_v1");
  }

  if (!priv->xdg_wm_base && !priv->fullscreen_shell) {
    /* If wl_surface and wl_display are passed via GstContext
     * xdg_shell and zwp_fullscreen_shell are not used.
     * In this case is correct to continue.
     */
    g_warning ("Could not bind to either xdg_wm_base or zwp_fullscreen_shell, "
        "video display may not work properly.");
  }

  if (!priv->seat) {
    GST_INFO_OBJECT (self, "Could not bind to wl_seat, input events "
        "may not work properly");
  }

  priv->thread = g_thread_try_new ("GstWlDisplay", gst_wl_display_thread_run,
      self, &err);
  if (err) {
    g_propagate_prefixed_error (error, err,
        "Failed to start thread for the display's events");
    gst_object_unref (self);
    return NULL;
  }

  return self;
}

/**
 * gst_wl_display_set_navigation:
 * @self: a #GstWlDisplay
 * @navigation: (nullable): a #GstNavigation implementation that will
 * receive input events, or %NULL to stop delivering input events
 *
 * Sets the #GstNavigation implementation that will receive input events
 * from the wl_seat associated with @self. The implementation is
 * referenced for the duration of the connection; passing %NULL stops
 * delivering input events.
 *
 * Since: 1.30
 */
void
gst_wl_display_set_navigation (GstWlDisplay * self, GstNavigation * navigation)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  if (priv->seat)
    gst_wl_seat_set_interface (priv->seat, navigation);
}

/*
 * gst_wl_display_sync_store:
 * @self: the #GstWlDisplay
 * @callback: (out): location to store the resulting #wl_callback pointer
 * @listener: a listener to attach to the new callback
 * @data: user data to pass to @listener
 *
 * Like wl_display_sync(), but the resulting callback pointer is
 * written into @callback while the internal sync mutex is still held.
 *
 * A sync function that returns the callback to the caller and lets the
 * caller publish it is racy: if the Wayland event thread dispatches and
 * destroys the callback before the caller stores the pointer, the caller
 * will end up writing a stale pointer to its own field, which then leads
 * to a double-free during teardown.
 *
 * This function avoids that race by combining "create + listener-attach
 * + store" into a single critical section, so by the time the mutex is
 * released the pointer in @callback is either already valid or already
 * cleared by the dispatched listener.
 *
 * Since: 1.30
 */
void
gst_wl_display_sync_store (GstWlDisplay * self,
    struct wl_callback **callback,
    const struct wl_callback_listener *listener, gpointer data)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  struct wl_callback *new_callback;

  g_rec_mutex_lock (&priv->sync_mutex);

  new_callback = wl_display_sync (priv->display_wrapper);
  if (new_callback && listener)
    wl_callback_add_listener (new_callback, listener, data);

  /* Store the callback while holding sync_mutex so it cannot be dispatched and
   * destroyed before the caller publishes the pointer. */
  *callback = new_callback;

  g_rec_mutex_unlock (&priv->sync_mutex);
}

/*
 * gst_wl_display_object_destroy:
 * @self: a #GstWlDisplay
 * @object: location of the object pointer to destroy
 * @destroy_func: a #GDestroyNotify for the object
 *
 * A synchronized version of a destroy function that ensures that, once
 * this function returns, @destroy_func has either already completed or
 * will never be called.
 *
 * Since: 1.30
 */
void
gst_wl_display_object_destroy (GstWlDisplay * self,
    gpointer * object, GDestroyNotify destroy_func)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  g_rec_mutex_lock (&priv->sync_mutex);

  if (*object) {
    destroy_func (*object);
    *object = NULL;
  }

  g_rec_mutex_unlock (&priv->sync_mutex);
}

/*
 * gst_wl_display_callback_destroy:
 * @self: a #GstWlDisplay
 * @callback: location of the #wl_callback pointer to destroy
 *
 * A synchronized version of wl_callback_destroy() that ensures that,
 * once this function returns, the callback will either have already
 * been destroyed or will never be dispatched.
 *
 * Since: 1.30
 */
void
gst_wl_display_callback_destroy (GstWlDisplay * self,
    struct wl_callback **callback)
{
  gst_wl_display_object_destroy (self, (gpointer *) callback,
      (GDestroyNotify) wl_callback_destroy);
}

/*
 * gst_wl_display_get_display:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none): The #wl_display
 *
 * Since: 1.30
 */
struct wl_display *
gst_wl_display_get_display (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->display;
}

/*
 * gst_wl_display_get_event_queue:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none): The #wl_event_queue used by the display
 *
 * Since: 1.30
 */
struct wl_event_queue *
gst_wl_display_get_event_queue (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->queue;
}

/*
 * gst_wl_display_get_compositor:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none): The wl_compositor global
 *
 * Since: 1.30
 */
struct wl_compositor *
gst_wl_display_get_compositor (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->compositor;
}

/*
 * gst_wl_display_get_subcompositor:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The wl_subcompositor global, or
 *     %NULL if the compositor does not support it
 *
 * Since: 1.30
 */
struct wl_subcompositor *
gst_wl_display_get_subcompositor (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->subcompositor;
}

/*
 * gst_wl_display_get_xdg_wm_base:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The xdg_wm_base global, or %NULL
 *     if the compositor does not support xdg-shell
 *
 * Since: 1.30
 */
struct xdg_wm_base *
gst_wl_display_get_xdg_wm_base (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->xdg_wm_base;
}

/*
 * gst_wl_display_get_fullscreen_shell_v1:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The zwp_fullscreen_shell_v1
 *     global, or %NULL if the compositor does not support it
 *
 * Since: 1.30
 */
struct zwp_fullscreen_shell_v1 *
gst_wl_display_get_fullscreen_shell_v1 (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->fullscreen_shell;
}

/*
 * gst_wl_display_get_viewporter:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The wp_viewporter global, or %NULL
 *     if the compositor does not support it
 */
struct wp_viewporter *
gst_wl_display_get_viewporter (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->viewporter;
}

/**
 * gst_wl_display_has_viewporter:
 * @self: a #GstWlDisplay
 *
 * Checks if the compositor supports the wp_viewporter protocol.
 *
 * Returns: %TRUE if the wp_viewporter protocol is supported
 *
 * Since: 1.30
 */
gboolean
gst_wl_display_has_viewporter (GstWlDisplay * self)
{
  return gst_wl_display_get_viewporter (self) != NULL;
}

/*
 * gst_wl_display_get_shm:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none): The wl_shm global
 *
 * Since: 1.30
 */
struct wl_shm *
gst_wl_display_get_shm (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->shm;
}

/*
 * gst_wl_display_get_dmabuf_v1:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The zwp_linux_dmabuf_v1 global,
 *     or %NULL if the compositor does not support it
 *
 * Since: 1.30
 */
struct zwp_linux_dmabuf_v1 *
gst_wl_display_get_dmabuf_v1 (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->dmabuf;
}

/**
 * gst_wl_display_fill_shm_format_list:
 * @self: A #GstWlDisplay
 * @format_list: A #GValue of type #GST_TYPE_LIST
 *
 * Append supported SHM formats to a given list, suitable for use with the "format" caps value.
 *
 * Since: 1.26
 */
void
gst_wl_display_fill_shm_format_list (GstWlDisplay * self, GValue * format_list)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GValue value = G_VALUE_INIT;
  guint fmt;
  GstVideoFormat gfmt;

  for (gint i = 0; i < priv->shm_formats->len; i++) {
    fmt = g_array_index (priv->shm_formats, uint32_t, i);
    gfmt = gst_wl_shm_format_to_video_format (fmt);
    if (gfmt != GST_VIDEO_FORMAT_UNKNOWN) {
      g_value_init (&value, G_TYPE_STRING);
      g_value_set_static_string (&value, gst_video_format_to_string (gfmt));
      gst_value_list_append_and_take_value (format_list, &value);
    }
  }
}

/**
 * gst_wl_display_fill_dmabuf_format_list:
 * @self: A #GstWlDisplay
 * @format_list: A #GValue of type #GST_TYPE_LIST
 *
 * Append supported DRM formats to a given list, suitable for use with the "drm-format" caps value.
 *
 * Since: 1.26
 */
void
gst_wl_display_fill_dmabuf_format_list (GstWlDisplay * self,
    GValue * format_list)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GValue value = G_VALUE_INIT;
  guint fmt;
  guint64 mod;

  for (gint i = 0; i < priv->dmabuf_formats->len; i++) {
    fmt = g_array_index (priv->dmabuf_formats, uint32_t, i);
    mod = g_array_index (priv->dmabuf_modifiers, guint64, i);
    g_value_init (&value, G_TYPE_STRING);
    g_value_take_string (&value, gst_video_dma_drm_fourcc_to_string (fmt, mod));
    gst_value_list_append_and_take_value (format_list, &value);
  }
}

/*
 * gst_wl_display_get_single_pixel_buffer_manager_v1:
 * @self: a #GstWlDisplay
 *
 * Returns: (transfer none) (nullable): The
 *     wp_single_pixel_buffer_manager_v1 global, or %NULL if the
 *     compositor does not support it
 *
 * Since: 1.30
 */
struct wp_single_pixel_buffer_manager_v1 *
gst_wl_display_get_single_pixel_buffer_manager_v1 (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->single_pixel_buffer;
}

/**
 * gst_wl_display_has_own_display:
 * @self: a #GstWlDisplay
 *
 * Returns: %TRUE if the #GstWlDisplay owns its wl_display and will
 *     destroy it on finalization
 *
 * Since: 1.30
 */
gboolean
gst_wl_display_has_own_display (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->own_display;
}

/*
 * gst_wl_display_get_color_manager_v1:
 * @self: A #GstWlDisplay
 *
 * Returns: (transfer none): The color manager global or %NULL
 *
 * Since: 1.28
 */
struct wp_color_manager_v1 *
gst_wl_display_get_color_manager_v1 (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->color;
}

/*
 * gst_wl_display_get_color_representation_manager_v1:
 * @self: A #GstWlDisplay
 *
 * Returns: (transfer none): The color representation global or %NULL
 *
 * Since: 1.28
 */
struct wp_color_representation_manager_v1 *
gst_wl_display_get_color_representation_manager_v1 (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->color_representation;
}

/*
 * gst_wl_display_is_color_parametric_creator_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports parametric image descriptions
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_is_color_parametric_creator_supported (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->color_parametric_creator_supported;
}

/*
 * gst_wl_display_is_color_mastering_display_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports mastering display primaries
 *          image descriptions
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_is_color_mastering_display_supported (GstWlDisplay * self)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);

  return priv->color_mastering_display_supported;
}

/*
 * gst_wl_display_is_color_transfer_function_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports @transfer_function
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_is_color_transfer_function_supported (GstWlDisplay * self,
    uint32_t transfer_function)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  guint i;

  /* A value of 0 is invalid and will never be present in the list of enums. */
  if (transfer_function == 0)
    return FALSE;

  for (i = 0; i < priv->color_transfer_functions->len; i++) {
    uint32_t candidate =
        g_array_index (priv->color_transfer_functions, uint32_t, i);

    if (candidate == transfer_function)
      return TRUE;
  }

  return FALSE;
}

/*
 * gst_wl_display_are_color_primaries_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports @primaries
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_are_color_primaries_supported (GstWlDisplay * self,
    uint32_t primaries)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  guint i;

  /* A value of 0 is invalid and will never be present in the list of enums. */
  if (primaries == 0)
    return FALSE;

  for (i = 0; i < priv->color_primaries->len; i++) {
    uint32_t candidate = g_array_index (priv->color_primaries, uint32_t, i);

    if (candidate == primaries)
      return TRUE;
  }

  return FALSE;
}

/*
 * gst_wl_display_is_color_alpha_mode_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports @alpha_mode
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_is_color_alpha_mode_supported (GstWlDisplay * self,
    uint32_t alpha_mode)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  guint i;

  for (i = 0; i < priv->color_alpha_modes->len; i++) {
    uint32_t candidate = g_array_index (priv->color_alpha_modes, uint32_t, i);

    if (candidate == alpha_mode)
      return TRUE;
  }

  return FALSE;
}

/*
 * gst_wl_display_are_color_coefficients_supported:
 * @self: A #GstWlDisplay
 *
 * Returns: %TRUE if the compositor supports the combination of @coefficients and @range
 *
 * Since: 1.28
 */
gboolean
gst_wl_display_are_color_coefficients_supported (GstWlDisplay * self,
    uint32_t coefficients, uint32_t range)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  guint i;

  /* A value of 0 is invalid and will never be present in the list of enums. */
  if (coefficients == 0 || range == 0)
    return FALSE;

  for (i = 0; i < priv->color_coefficients->len; i++) {
    uint32_t candidate = g_array_index (priv->color_coefficients, uint32_t, i);
    uint32_t candidate_range =
        g_array_index (priv->color_coefficients_range, uint32_t, i);

    if (candidate == coefficients && candidate_range == range)
      return TRUE;
  }

  return FALSE;
}

/*
* gst_wl_display_get_output_by_name:
* @self: A #GstWlDisplay
* @output_name: Name of the output
*
* Lookup for a wl_output with the specified name.
*
* Returns: (transfer full): A #GstWlOutput or %NULL if not found.
*
* Since: 1.28
*/
GstWlOutput *
gst_wl_display_get_output_by_name (GstWlDisplay * self,
    const gchar * output_name)
{
  GstWlDisplayPrivate *priv = gst_wl_display_get_instance_private (self);
  GstWlOutput *output;

  g_mutex_lock (&priv->outputs_mutex);
  output = GST_WL_OUTPUT (g_hash_table_lookup (priv->outputs, output_name));
  if (output)
    g_object_ref (output);
  g_mutex_unlock (&priv->outputs_mutex);

  return output;
}

/*
 * GStreamer
 * Copyright (C) 2015 Matthew Waters <matthew@centricular.com>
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

/**
 * SECTION:element-vulkansink
 * @title: vulkansink
 *
 * vulkansink renders video frames to a drawable on a local or remote
 * display using Vulkan.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

//#include <gst/video/videooverlay.h>

#include "gstvulkanelements.h"
#include "vksink.h"

GST_DEBUG_CATEGORY (gst_debug_vulkan_sink);
#define GST_CAT_DEFAULT gst_debug_vulkan_sink

#define GST_VULKAN_SINK(obj)            ((GstVulkanSink *) obj)
#define GST_VULKAN_SINK_GET_CLASS(obj)  (G_TYPE_INSTANCE_GET_CLASS ((obj), G_TYPE_FROM_INSTANCE (obj), GstVulkanSinkClass))
#define GST_VULKAN_SINK_CLASS(klass)    ((GstVulkanSinkClass *) klass)

#define SINK_LOCK(obj)    g_mutex_lock (&GST_VULKAN_SINK (obj)->lock)
#define SINK_UNLOCK(obj)  g_mutex_unlock (&GST_VULKAN_SINK (obj)->lock)

typedef struct _GstVulkanSink GstVulkanSink;
typedef struct _GstVulkanSinkClass GstVulkanSinkClass;

static GstElementClass *parent_class = NULL;

struct CData
{
  gchar *description;
  gint device_index;
};

#define DEFAULT_FORCE_ASPECT_RATIO TRUE
#define DEFAULT_PIXEL_ASPECT_RATIO_N 0
#define DEFAULT_PIXEL_ASPECT_RATIO_D 1

static void gst_vulkan_sink_init (GTypeInstance * instance, gpointer g_class);
static void gst_vulkan_sink_finalize (GObject * object);
static void gst_vulkan_sink_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * param_spec);
static void gst_vulkan_sink_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * param_spec);

static gboolean gst_vulkan_sink_query (GstBaseSink * bsink, GstQuery * query);
static void gst_vulkan_sink_set_context (GstElement * element,
    GstContext * context);

static GstStateChangeReturn
gst_vulkan_sink_change_state (GstElement * element, GstStateChange transition);

static void gst_vulkan_sink_get_times (GstBaseSink * bsink, GstBuffer * buf,
    GstClockTime * start, GstClockTime * end);
static gboolean gst_vulkan_sink_set_caps (GstBaseSink * bsink, GstCaps * caps);
static GstCaps *gst_vulkan_sink_get_caps (GstBaseSink * bsink,
    GstCaps * filter);
static GstFlowReturn gst_vulkan_sink_prepare (GstBaseSink * bsink,
    GstBuffer * buf);
static GstFlowReturn gst_vulkan_sink_show_frame (GstVideoSink * bsink,
    GstBuffer * buf);

static void gst_vulkan_sink_video_overlay_init (GstVideoOverlayInterface *
    iface);

static void gst_vulkan_sink_navigation_interface_init (GstNavigationInterface *
    iface);
static void gst_vulkan_sink_key_event_cb (GstVulkanWindow * window,
    char *event_name, char *key_string, GstVulkanSink * vk_sink);
static void gst_vulkan_sink_mouse_event_cb (GstVulkanWindow * window,
    char *event_name, int button, double posx, double posy,
    GstVulkanSink * vk_sink);


static GstStaticPadTemplate gst_vulkan_sink_template =
GST_STATIC_PAD_TEMPLATE ("sink",
    GST_PAD_SINK,
    GST_PAD_ALWAYS,
    GST_STATIC_CAPS (GST_VIDEO_CAPS_MAKE_WITH_FEATURES
        (GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE,
            GST_VULKAN_SWAPPER_VIDEO_FORMATS)));

enum
{
  PROP_0,
  PROP_FORCE_ASPECT_RATIO,
  PROP_PIXEL_ASPECT_RATIO,
  PROP_DEVICE,
};

enum
{
  SIGNAL_0,
  LAST_SIGNAL
};

/* static guint gst_vulkan_sink_signals[LAST_SIGNAL] = { 0 }; */

#define gst_vulkan_sink_parent_class parent_class

static void
gst_vulkan_sink_class_init (gpointer g_klass, gpointer class_data)
{
  GObjectClass *gobject_class;
  GstElementClass *gstelement_class;
  GstBaseSinkClass *gstbasesink_class;
  GstVideoSinkClass *gstvideosink_class;
  GstElementClass *element_class;
  GstVulkanSinkClass *vk_sink_class = GST_VULKAN_SINK_CLASS (g_klass);

  gobject_class = (GObjectClass *) g_klass;
  gstelement_class = (GstElementClass *) g_klass;
  gstbasesink_class = (GstBaseSinkClass *) g_klass;
  gstvideosink_class = (GstVideoSinkClass *) g_klass;
  element_class = GST_ELEMENT_CLASS (g_klass);
  struct CData *cdata = class_data;
  gchar *long_name;
  const gchar *name;

  name = "Vulkan Video sink";

  if (cdata->description)
    long_name = g_strdup_printf ("%s on %s", name, cdata->description);
  else
    long_name = g_strdup (name);

  vk_sink_class->device_index = cdata->device_index;

  gobject_class->set_property = gst_vulkan_sink_set_property;
  gobject_class->get_property = gst_vulkan_sink_get_property;

  g_object_class_install_property (gobject_class, PROP_FORCE_ASPECT_RATIO,
      g_param_spec_boolean ("force-aspect-ratio", "Force aspect ratio",
          "When enabled, scaling will respect original aspect ratio",
          DEFAULT_FORCE_ASPECT_RATIO,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

  g_object_class_install_property (gobject_class, PROP_PIXEL_ASPECT_RATIO,
      gst_param_spec_fraction ("pixel-aspect-ratio", "Pixel Aspect Ratio",
          "The pixel aspect ratio of the device", 0, 1, G_MAXINT, 1, 1, 1,
          G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

  g_object_class_install_property (gobject_class, PROP_DEVICE,
      g_param_spec_object ("device", "Device", "Vulkan device",
          GST_TYPE_VULKAN_DEVICE, G_PARAM_READABLE | G_PARAM_STATIC_STRINGS));

  gst_element_class_set_metadata (element_class, long_name,
      "Sink/Video", "A videosink based on Vulkan",
      "Matthew Waters <matthew@centricular.com>");

  parent_class = g_type_class_peek_parent (g_klass);

  gst_element_class_add_static_pad_template (element_class,
      &gst_vulkan_sink_template);

  gobject_class->finalize = gst_vulkan_sink_finalize;

  gstelement_class->change_state = gst_vulkan_sink_change_state;
  gstelement_class->set_context = gst_vulkan_sink_set_context;
  gstbasesink_class->query = GST_DEBUG_FUNCPTR (gst_vulkan_sink_query);
  gstbasesink_class->set_caps = gst_vulkan_sink_set_caps;
  gstbasesink_class->get_caps = gst_vulkan_sink_get_caps;
  gstbasesink_class->get_times = gst_vulkan_sink_get_times;
  gstbasesink_class->prepare = gst_vulkan_sink_prepare;

  gstvideosink_class->show_frame =
      GST_DEBUG_FUNCPTR (gst_vulkan_sink_show_frame);

  g_free (long_name);
  g_free (cdata->description);
  g_free (cdata);
}

static gpointer
_register_debug_category (gpointer data)
{
  GST_DEBUG_CATEGORY_INIT (gst_debug_vulkan_sink,
      "vulkansink", 0, "Vulkan Video Sink");

  return NULL;
}

gboolean
gst_vulkan_sink_register (GstPlugin * plugin, GstVulkanDevice * device,
    guint rank)
{
  static GOnce debug_once = G_ONCE_INIT;
  GType g_define_type_id;
  GTypeInfo type_info = {
    .class_size = sizeof (GstVulkanSinkClass),
    .class_init = gst_vulkan_sink_class_init,
    .instance_size = sizeof (GstVulkanSink),
    .instance_init = gst_vulkan_sink_init,
  };
  struct CData *cdata;
  gboolean ret;
  gchar *type_name, *feature_name;

  cdata = g_new (struct CData, 1);
  cdata->description = NULL;
  cdata->device_index = device->physical_device->device_index;

  g_return_val_if_fail (GST_IS_PLUGIN (plugin), FALSE);

  gst_vulkan_create_feature_name (device, "GstVulkanSink",
      "GstVulkanDevice%dSink", &type_name, "vulkansink",
      "vulkandevice%dsink", &feature_name, &cdata->description, &rank);

  type_info.class_data = cdata;

  g_once (&debug_once, _register_debug_category, NULL);

  g_define_type_id = g_type_register_static (GST_TYPE_VIDEO_SINK,
      type_name, &type_info, 0);
  G_IMPLEMENT_INTERFACE (GST_TYPE_VIDEO_OVERLAY,
      gst_vulkan_sink_video_overlay_init);
  G_IMPLEMENT_INTERFACE (GST_TYPE_NAVIGATION,
      gst_vulkan_sink_navigation_interface_init);

  ret = gst_vulkan_register_feature (plugin, device, g_define_type_id,
      feature_name, rank);

  g_free (type_name);
  g_free (feature_name);

  return ret;
}

static void
gst_vulkan_sink_init (GTypeInstance * instance, gpointer g_class)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (instance);
  vk_sink->force_aspect_ratio = DEFAULT_FORCE_ASPECT_RATIO;
  vk_sink->par_n = DEFAULT_PIXEL_ASPECT_RATIO_N;
  vk_sink->par_d = DEFAULT_PIXEL_ASPECT_RATIO_D;

  g_mutex_init (&vk_sink->lock);
}

static void
gst_vulkan_sink_finalize (GObject * object)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (object);

  g_mutex_clear (&vk_sink->lock);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

/* The swapper is created in READY->PAUSED and released again in the other
 * direction, so grab a strong reference under the mutex here. */
static GstVulkanSwapper *
_ref_swapper (GstVulkanSink * vk_sink)
{
  GstVulkanSwapper *swapper;

  SINK_LOCK (vk_sink);
  swapper = vk_sink->swapper ? gst_object_ref (vk_sink->swapper) : NULL;
  SINK_UNLOCK (vk_sink);

  return swapper;
}

static void
gst_vulkan_sink_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (object);
  GstVulkanSwapper *swapper;

  switch (prop_id) {
    case PROP_FORCE_ASPECT_RATIO:
      SINK_LOCK (vk_sink);
      vk_sink->force_aspect_ratio = g_value_get_boolean (value);
      SINK_UNLOCK (vk_sink);
      swapper = _ref_swapper (vk_sink);
      if (swapper) {
        g_object_set_property (G_OBJECT (swapper), "force-aspect-ratio", value);
        gst_object_unref (swapper);
      }
      break;
    case PROP_PIXEL_ASPECT_RATIO:
      SINK_LOCK (vk_sink);
      vk_sink->par_n = gst_value_get_fraction_numerator (value);
      vk_sink->par_d = gst_value_get_fraction_denominator (value);
      SINK_UNLOCK (vk_sink);
      swapper = _ref_swapper (vk_sink);
      if (swapper) {
        g_object_set_property (G_OBJECT (swapper), "pixel-aspect-ratio", value);
        gst_object_unref (swapper);
      }
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_vulkan_sink_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (object);
  GstVulkanDevice *device;
  gboolean force_aspect_ratio;
  gint par_n, par_d;

  switch (prop_id) {
    case PROP_FORCE_ASPECT_RATIO:
      SINK_LOCK (vk_sink);
      force_aspect_ratio = vk_sink->force_aspect_ratio;
      SINK_UNLOCK (vk_sink);
      g_value_set_boolean (value, force_aspect_ratio);
      break;
    case PROP_PIXEL_ASPECT_RATIO:
      SINK_LOCK (vk_sink);
      par_n = vk_sink->par_n;
      par_d = vk_sink->par_d;
      SINK_UNLOCK (vk_sink);
      gst_value_set_fraction (value, par_n, par_d);
      break;
    case PROP_DEVICE:
      SINK_LOCK (vk_sink);
      device = vk_sink->device ? gst_object_ref (vk_sink->device) : NULL;
      SINK_UNLOCK (vk_sink);
      g_value_take_object (value, device);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static gboolean
gst_vulkan_sink_query (GstBaseSink * bsink, GstQuery * query)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (bsink);

  switch (GST_QUERY_TYPE (query)) {
    case GST_QUERY_CONTEXT:{
      GstVulkanDisplay *display;
      GstVulkanInstance *instance;
      GstVulkanDevice *device;
      GstVulkanQueue *queue = NULL;
      GstVulkanSwapper *swapper;
      gboolean handled = FALSE;

      SINK_LOCK (vk_sink);
      display = vk_sink->display ? gst_object_ref (vk_sink->display) : NULL;
      instance = vk_sink->instance ? gst_object_ref (vk_sink->instance) : NULL;
      device = vk_sink->device ? gst_object_ref (vk_sink->device) : NULL;
      SINK_UNLOCK (vk_sink);

      handled =
          gst_vulkan_requested_extensions_handle_context_query (GST_ELEMENT
          (vk_sink), query, GST_PAD_SRC, instance);
      if (!handled)
        handled = gst_vulkan_handle_context_query (GST_ELEMENT (vk_sink),
            query, display, instance, device);

      gst_clear_object (&display);
      gst_clear_object (&instance);
      gst_clear_object (&device);

      if (handled)
        return TRUE;

      /* The swapper only exists from READY_TO_PAUSED on, but upstream elements
       * can already query the queue during NULL_TO_READY. */
      swapper = _ref_swapper (vk_sink);
      if (swapper) {
        if (swapper->exec)
          queue = gst_vulkan_operation_get_command_pool (swapper->exec)->queue;

        handled = gst_vulkan_queue_handle_context_query (GST_ELEMENT (vk_sink),
            query, queue);
        gst_object_unref (swapper);
      }

      if (handled)
        return TRUE;

      break;
    }
    default:
      break;
  }

  return GST_BASE_SINK_CLASS (parent_class)->query (bsink, query);
}

static void
gst_vulkan_sink_set_context (GstElement * element, GstContext * context)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (element);
  GstVulkanDisplay *display = NULL, *replaced_display = NULL;
  GstVulkanInstance *instance = NULL, *replaced_instance = NULL;

  gst_vulkan_handle_set_context (element, context, &display, &instance);

  SINK_LOCK (vk_sink);
  if (display) {
    replaced_display = vk_sink->display;
    vk_sink->display = g_steal_pointer (&display);
  }
  if (instance) {
    replaced_instance = vk_sink->instance;
    vk_sink->instance = g_steal_pointer (&instance);
  }
  SINK_UNLOCK (vk_sink);

  gst_clear_object (&replaced_display);
  gst_clear_object (&replaced_instance);

  GST_ELEMENT_CLASS (parent_class)->set_context (element, context);
}

static GstStateChangeReturn
gst_vulkan_sink_change_state (GstElement * element, GstStateChange transition)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (element);
  GstVulkanSinkClass *klass = GST_VULKAN_SINK_GET_CLASS (element);
  GstStateChangeReturn ret = GST_STATE_CHANGE_SUCCESS;
  GstVulkanSwapper *swapper = NULL;
  GstVulkanWindow *window = NULL;
  guintptr window_handle;
  GError *error = NULL;

  GST_DEBUG ("changing state: %s => %s",
      gst_state_get_name (GST_STATE_TRANSITION_CURRENT (transition)),
      gst_state_get_name (GST_STATE_TRANSITION_NEXT (transition)));

  switch (transition) {
    case GST_STATE_CHANGE_NULL_TO_READY:{
      GstVulkanDisplay *display, *old_display;
      GstVulkanInstance *instance, *old_instance;
      GstVulkanDevice *device, *old_device;
      gboolean ok;

      SINK_LOCK (vk_sink);
      display = vk_sink->display ? gst_object_ref (vk_sink->display) : NULL;
      instance = vk_sink->instance ? gst_object_ref (vk_sink->instance) : NULL;
      device = vk_sink->device ? gst_object_ref (vk_sink->device) : NULL;
      SINK_UNLOCK (vk_sink);

      ok = gst_vulkan_ensure_element_data (element, &display, &instance);
      if (!ok) {
        GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
            ("Failed to retrieve vulkan instance/display"), (NULL));
      } else {
        ok = gst_vulkan_ensure_element_device (element, instance, &device,
            klass->device_index);
      }

      SINK_LOCK (vk_sink);
      old_display = vk_sink->display;
      old_instance = vk_sink->instance;
      old_device = vk_sink->device;
      if (ok) {
        vk_sink->display = g_steal_pointer (&display);
        vk_sink->instance = g_steal_pointer (&instance);
        vk_sink->device = g_steal_pointer (&device);
      } else {
        vk_sink->display = NULL;
        vk_sink->instance = NULL;
        vk_sink->device = NULL;
      }
      SINK_UNLOCK (vk_sink);

      gst_clear_object (&old_display);
      gst_clear_object (&old_instance);
      gst_clear_object (&old_device);
      gst_clear_object (&display);
      gst_clear_object (&instance);
      gst_clear_object (&device);

      if (!ok)
        return GST_STATE_CHANGE_FAILURE;
      break;
    }
    case GST_STATE_CHANGE_READY_TO_PAUSED:
      /* FIXME: this probably doesn't need to be so early in the setup process */
    {
      GstVulkanDisplay *display;

      SINK_LOCK (vk_sink);
      display = vk_sink->display ? gst_object_ref (vk_sink->display) : NULL;
      SINK_UNLOCK (vk_sink);

      window = gst_vulkan_display_create_window (display);
      gst_clear_object (&display);
    }
      if (!window) {
        GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
            ("Failed to create a window"), (NULL));
        return GST_STATE_CHANGE_FAILURE;
      }

      SINK_LOCK (vk_sink);
      window_handle = vk_sink->set_window_handle;
      SINK_UNLOCK (vk_sink);
      if (!window_handle)
        gst_video_overlay_prepare_window_handle (GST_VIDEO_OVERLAY (vk_sink));

      /* prepare_window_handle() may have set the handle meanwhile */
      SINK_LOCK (vk_sink);
      window_handle = vk_sink->set_window_handle;
      SINK_UNLOCK (vk_sink);
      if (window_handle)
        gst_vulkan_window_set_window_handle (window, window_handle);

      if (!gst_vulkan_window_open (window, &error)) {
        GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
            ("Failed to open window"), ("%s", error ? error->message : ""));
        g_clear_error (&error);
        gst_object_unref (window);
        return GST_STATE_CHANGE_FAILURE;
      }

      {
        GstVulkanDevice *device;

        SINK_LOCK (vk_sink);
        device = vk_sink->device ? gst_object_ref (vk_sink->device) : NULL;
        SINK_UNLOCK (vk_sink);

        swapper = gst_vulkan_swapper_new (device, window);
        gst_clear_object (&device);
      }
      if (!swapper) {
        GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
            ("Failed to create a swapper"), (NULL));
        gst_object_unref (window);
        return GST_STATE_CHANGE_FAILURE;
      }

      {
        GstVulkanQueue *queue = NULL;
        GError *error = NULL;

        gst_vulkan_queue_run_context_query (GST_ELEMENT (vk_sink), &queue);
        gboolean chosen =
            gst_vulkan_swapper_choose_queue (swapper, queue, &error);
        gst_clear_object (&queue);
        if (!chosen) {
          GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
              ("Swapper failed to choose a compatible Vulkan Queue"),
              ("%s", error ? error->message : ""));
          g_clear_error (&error);
          gst_object_unref (swapper);
          gst_object_unref (window);
          return GST_STATE_CHANGE_FAILURE;
        }
      }

      vk_sink->key_sig_id =
          g_signal_connect (window, "key-event",
          G_CALLBACK (gst_vulkan_sink_key_event_cb), vk_sink);
      vk_sink->mouse_sig_id =
          g_signal_connect (window, "mouse-event",
          G_CALLBACK (gst_vulkan_sink_mouse_event_cb), vk_sink);

      SINK_LOCK (vk_sink);
      g_object_set (swapper, "force-aspect-ratio", vk_sink->force_aspect_ratio,
          "pixel-aspect-ratio", vk_sink->par_n, vk_sink->par_d, NULL);
      vk_sink->window = g_steal_pointer (&window);
      vk_sink->swapper = g_steal_pointer (&swapper);
      SINK_UNLOCK (vk_sink);

      break;
    case GST_STATE_CHANGE_PAUSED_TO_PLAYING:
      break;
    default:
      break;
  }

  ret = GST_ELEMENT_CLASS (parent_class)->change_state (element, transition);
  if (ret == GST_STATE_CHANGE_FAILURE)
    return ret;

  switch (transition) {
    case GST_STATE_CHANGE_PLAYING_TO_PAUSED:
      break;
    case GST_STATE_CHANGE_PAUSED_TO_READY:
      SINK_LOCK (vk_sink);
      swapper = vk_sink->swapper;
      vk_sink->swapper = NULL;
      window = vk_sink->window;
      vk_sink->window = NULL;
      SINK_UNLOCK (vk_sink);

      gst_clear_object (&swapper);
      if (window) {
        gst_vulkan_window_close (window);

        if (vk_sink->key_sig_id)
          g_signal_handler_disconnect (window, vk_sink->key_sig_id);
        vk_sink->key_sig_id = 0;
        if (vk_sink->mouse_sig_id)
          g_signal_handler_disconnect (window, vk_sink->mouse_sig_id);
        vk_sink->mouse_sig_id = 0;

        gst_object_unref (window);
      }
      break;
    case GST_STATE_CHANGE_READY_TO_NULL:{
      GstVulkanDisplay *display;
      GstVulkanInstance *instance;
      GstVulkanDevice *device;

      SINK_LOCK (vk_sink);
      display = g_steal_pointer (&vk_sink->display);
      instance = g_steal_pointer (&vk_sink->instance);
      device = g_steal_pointer (&vk_sink->device);
      SINK_UNLOCK (vk_sink);

      gst_clear_object (&display);
      gst_clear_object (&instance);
      gst_clear_object (&device);
      break;
    }
    default:
      break;
  }

  return ret;
}

static void
gst_vulkan_sink_get_times (GstBaseSink * bsink, GstBuffer * buf,
    GstClockTime * start, GstClockTime * end)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (bsink);
  gint fps_n, fps_d;

  if (GST_BUFFER_TIMESTAMP_IS_VALID (buf)) {
    *start = GST_BUFFER_TIMESTAMP (buf);
    if (GST_BUFFER_DURATION_IS_VALID (buf)) {
      *end = *start + GST_BUFFER_DURATION (buf);
    } else {
      SINK_LOCK (vk_sink);
      fps_n = GST_VIDEO_INFO_FPS_N (&vk_sink->v_info);
      fps_d = GST_VIDEO_INFO_FPS_D (&vk_sink->v_info);
      SINK_UNLOCK (vk_sink);

      if (fps_n > 0)
        *end = *start + gst_util_uint64_scale_int (GST_SECOND, fps_d, fps_n);
    }
  }
}

static GstCaps *
gst_vulkan_sink_get_caps (GstBaseSink * bsink, GstCaps * filter)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (bsink);
  GstCaps *tmp = NULL;
  GstCaps *result = NULL;
  GstVulkanSwapper *swapper;
  GError *error = NULL;

  swapper = _ref_swapper (vk_sink);
  if (swapper) {
    result = gst_vulkan_swapper_get_supported_caps (swapper, &error);
    gst_object_unref (swapper);
    if (!result) {
      GST_ELEMENT_ERROR (bsink, RESOURCE, NOT_FOUND, ("%s",
              error ? error->message : ""), (NULL));
      g_clear_error (&error);
      return NULL;
    }
    return result;
  }

  tmp = gst_pad_get_pad_template_caps (GST_BASE_SINK_PAD (bsink));

  if (filter) {
    GST_DEBUG_OBJECT (bsink, "intersecting with filter caps %" GST_PTR_FORMAT,
        filter);

    result = gst_caps_intersect_full (filter, tmp, GST_CAPS_INTERSECT_FIRST);
    gst_caps_unref (tmp);
  } else {
    result = tmp;
  }

  GST_DEBUG_OBJECT (bsink, "returning caps: %" GST_PTR_FORMAT, result);

  return result;
}

static gboolean
_configure_display_from_info (GstVulkanSink * vk_sink, GstVideoInfo * vinfo)
{
  guint display_ratio_num, display_ratio_den;
  gint display_par_n, display_par_d;
  gint par_n, par_d;
  gint width, height;
  gboolean ok;

  width = GST_VIDEO_INFO_WIDTH (vinfo);
  height = GST_VIDEO_INFO_HEIGHT (vinfo);

  par_n = GST_VIDEO_INFO_PAR_N (vinfo);
  par_d = GST_VIDEO_INFO_PAR_D (vinfo);

  if (!par_n)
    par_n = 1;

  /* get display's PAR */
  SINK_LOCK (vk_sink);
  display_par_n = vk_sink->par_n;
  display_par_d = vk_sink->par_d;
  SINK_UNLOCK (vk_sink);
  if (display_par_n == 0 || display_par_d == 0) {
    display_par_n = 1;
    display_par_d = 1;
  }

  ok = gst_video_calculate_display_ratio (&display_ratio_num,
      &display_ratio_den, width, height, par_n, par_d, display_par_n,
      display_par_d);

  if (!ok)
    return FALSE;

  GST_TRACE ("PAR: %u/%u DAR:%u/%u", par_n, par_d, display_par_n,
      display_par_d);

  if (height % display_ratio_den == 0) {
    GST_DEBUG ("keeping video height");
    GST_VIDEO_SINK_WIDTH (vk_sink) = (guint)
        gst_util_uint64_scale_int (height, display_ratio_num,
        display_ratio_den);
    GST_VIDEO_SINK_HEIGHT (vk_sink) = height;
  } else if (width % display_ratio_num == 0) {
    GST_DEBUG ("keeping video width");
    GST_VIDEO_SINK_WIDTH (vk_sink) = width;
    GST_VIDEO_SINK_HEIGHT (vk_sink) = (guint)
        gst_util_uint64_scale_int (width, display_ratio_den, display_ratio_num);
  } else {
    GST_DEBUG ("approximating while keeping video height");
    GST_VIDEO_SINK_WIDTH (vk_sink) = (guint)
        gst_util_uint64_scale_int (height, display_ratio_num,
        display_ratio_den);
    GST_VIDEO_SINK_HEIGHT (vk_sink) = height;
  }
  GST_DEBUG ("scaling to %dx%d", GST_VIDEO_SINK_WIDTH (vk_sink),
      GST_VIDEO_SINK_HEIGHT (vk_sink));

  return TRUE;
}

static gboolean
gst_vulkan_sink_set_caps (GstBaseSink * bsink, GstCaps * caps)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (bsink);
  GError *error = NULL;
  GstVideoInfo v_info;
  GstVulkanSwapper *swapper;
  gboolean ok;

  GST_DEBUG_OBJECT (bsink, "set caps with %" GST_PTR_FORMAT, caps);

  if (!gst_video_info_from_caps (&v_info, caps))
    return FALSE;

  if (!_configure_display_from_info (vk_sink, &v_info))
    return FALSE;

  swapper = _ref_swapper (vk_sink);
  if (!swapper) {
    GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
        ("Failed to configure caps"), ("The sink has no window"));
    return FALSE;
  }

  ok = gst_vulkan_swapper_set_caps (swapper, caps, &error);
  gst_object_unref (swapper);
  if (!ok) {
    GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
        ("Failed to configure caps"), ("%s", error ? error->message : ""));
    g_clear_error (&error);
    return FALSE;
  }

  SINK_LOCK (vk_sink);
  vk_sink->v_info = v_info;
  SINK_UNLOCK (vk_sink);

  return TRUE;
}

static GstFlowReturn
gst_vulkan_sink_prepare (GstBaseSink * bsink, GstBuffer * buf)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (bsink);

  GST_TRACE_OBJECT (vk_sink, "preparing buffer %" GST_PTR_FORMAT, buf);

  if (GST_VIDEO_SINK_WIDTH (vk_sink) < 1 || GST_VIDEO_SINK_HEIGHT (vk_sink) < 1) {
    return GST_FLOW_NOT_NEGOTIATED;
  }

  return GST_FLOW_OK;
}

static GstFlowReturn
gst_vulkan_sink_show_frame (GstVideoSink * vsink, GstBuffer * buf)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (vsink);
  GstVulkanSwapper *swapper;
  GError *error = NULL;
  gboolean ok;

  GST_TRACE_OBJECT (vk_sink, "rendering buffer %" GST_PTR_FORMAT, buf);

  swapper = _ref_swapper (vk_sink);
  if (!swapper) {
    GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
        ("Failed to render buffer"), ("The sink has no window"));
    return GST_FLOW_ERROR;
  }

  ok = gst_vulkan_swapper_render_buffer (swapper, buf, &error);
  gst_object_unref (swapper);
  if (!ok) {
    GST_ELEMENT_ERROR (vk_sink, RESOURCE, NOT_FOUND,
        ("Failed to render buffer"), ("%s", error ? error->message : ""));
    g_clear_error (&error);
    return GST_FLOW_ERROR;
  }

  return GST_FLOW_OK;
}

static void
gst_vulkan_sink_set_window_handle (GstVideoOverlay * voverlay, guintptr handle)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (voverlay);

  SINK_LOCK (vk_sink);
  vk_sink->set_window_handle = handle;
  SINK_UNLOCK (vk_sink);
}

static void
gst_vulkan_sink_video_overlay_init (GstVideoOverlayInterface * iface)
{
  iface->set_window_handle = gst_vulkan_sink_set_window_handle;
}

static void
_display_size_to_stream_size (GstVulkanSink * vk_sink,
    GstVideoRectangle * display_rect, gdouble x, gdouble y, gdouble * stream_x,
    gdouble * stream_y)
{
  gdouble stream_width, stream_height;

  SINK_LOCK (vk_sink);
  stream_width = (gdouble) GST_VIDEO_INFO_WIDTH (&vk_sink->v_info);
  stream_height = (gdouble) GST_VIDEO_INFO_HEIGHT (&vk_sink->v_info);
  SINK_UNLOCK (vk_sink);

  /* from display coordinates to stream coordinates */
  if (display_rect->w > 0)
    *stream_x = (x - display_rect->x) / display_rect->w * stream_width;
  else
    *stream_x = 0.;

  /* clip to stream size */
  *stream_x = CLAMP (*stream_x, 0., stream_width);

  /* same for y-axis */
  if (display_rect->h > 0)
    *stream_y = (y - display_rect->y) / display_rect->h * stream_height;
  else
    *stream_y = 0.;

  *stream_y = CLAMP (*stream_y, 0., stream_height);

  GST_TRACE_OBJECT (vk_sink, "transform %fx%f into %fx%f", x, y, *stream_x,
      *stream_y);
}

static void
gst_vulkan_sink_navigation_send_event (GstNavigation * navigation,
    GstEvent * event)
{
  GstVulkanSink *vk_sink = GST_VULKAN_SINK (navigation);
  GstVideoRectangle display_rect;
  GstVulkanSwapper *swapper;
  gboolean handled;
  gdouble x, y;

  swapper = _ref_swapper (vk_sink);
  if (!swapper || !swapper->window) {
    gst_clear_object (&swapper);
    gst_event_unref (event);
    return;
  }

  event = gst_event_make_writable (event);

  gst_vulkan_swapper_get_surface_rectangles (swapper, NULL, NULL,
      &display_rect);
  gst_clear_object (&swapper);

  /* Converting pointer coordinates to the non scaled geometry */
  if (display_rect.w != 0 && display_rect.h != 0
      && gst_navigation_event_get_coordinates (event, &x, &y)) {
    gdouble stream_x, stream_y;

    _display_size_to_stream_size (vk_sink, &display_rect, x, y, &stream_x,
        &stream_y);
    gst_navigation_event_set_coordinates (event, stream_x, stream_y);
  }

  gst_event_ref (event);
  handled = gst_pad_push_event (GST_VIDEO_SINK_PAD (vk_sink), event);

  if (!handled)
    gst_element_post_message ((GstElement *) vk_sink,
        gst_navigation_message_new_event ((GstObject *) vk_sink, event));

  gst_event_unref (event);
}

static void
gst_vulkan_sink_navigation_interface_init (GstNavigationInterface * iface)
{
  iface->send_event_simple = gst_vulkan_sink_navigation_send_event;
}

static void
gst_vulkan_sink_key_event_cb (GstVulkanWindow * window, char *event_name, char
    *key_string, GstVulkanSink * vk_sink)
{
  GstEvent *event = NULL;

  GST_DEBUG_OBJECT (vk_sink, "event %s key %s pressed", event_name, key_string);
  /* FIXME: Add support for modifiers */
  if (0 == g_strcmp0 ("key-press", event_name))
    event =
        gst_navigation_event_new_key_press (key_string,
        GST_NAVIGATION_MODIFIER_NONE);
  else if (0 == g_strcmp0 ("key-release", event_name))
    event =
        gst_navigation_event_new_key_release (key_string,
        GST_NAVIGATION_MODIFIER_NONE);

  if (event)
    gst_navigation_send_event_simple (GST_NAVIGATION (vk_sink), event);
}

static void
gst_vulkan_sink_mouse_event_cb (GstVulkanWindow * window, char *event_name,
    int button, double posx, double posy, GstVulkanSink * vk_sink)
{
  GstEvent *event = NULL;

  /* FIXME: Add support for modifiers */
  GST_DEBUG_OBJECT (vk_sink, "event %s at %g, %g", event_name, posx, posy);
  if (0 == g_strcmp0 ("mouse-button-press", event_name))
    event =
        gst_navigation_event_new_mouse_button_press (button, posx, posy,
        GST_NAVIGATION_MODIFIER_NONE);
  else if (0 == g_strcmp0 ("mouse-button-release", event_name))
    event =
        gst_navigation_event_new_mouse_button_release (button, posx, posy,
        GST_NAVIGATION_MODIFIER_NONE);
  else if (0 == g_strcmp0 ("mouse-move", event_name))
    event =
        gst_navigation_event_new_mouse_move (posx, posy,
        GST_NAVIGATION_MODIFIER_NONE);

  if (event)
    gst_navigation_send_event_simple (GST_NAVIGATION (vk_sink), event);
}

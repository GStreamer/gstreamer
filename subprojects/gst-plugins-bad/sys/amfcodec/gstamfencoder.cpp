/* GStreamer
 * Copyright (C) 2022 Seungha Yang <seungha@centricular.com>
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

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <components/Component.h>
#include <core/Factory.h>
#include "gstamfencoder.h"
#include "gstamfd3dcommon.h"

#ifdef G_OS_WIN32
#include <gst/d3d11/gstd3d11.h>
#ifdef HAVE_GST_D3D12
#include <gst/d3d12/gstd3d12.h>
#endif
#include <wrl.h>
#include <mmsystem.h>
#endif //G_OS_WIN32
#ifdef HAVE_GST_VULKAN
#include "gstamfvkcommon.h"
#endif
#include <string.h>
#include <queue>
#include <algorithm>

#include "components/ColorSpace.h"

/* *INDENT-OFF* */
#ifdef G_OS_WIN32
using namespace Microsoft::WRL;
#endif //G_OS_WIN32
using namespace amf;
/* *INDENT-ON* */

/**
 * GstAmfEncPAActivityType:
 *
 * Determines whether activity analysis is performed on the Luma component
 * only (Y) or on both Luma and Chroma (YUV).
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_activity_get_type (void)
{
  static GType pa_activity_type = 0;
  static const GEnumValue activity_types[] = {
    /**
     * GstAmfEncPAActivityType::y:
     *
     * Activity analysis is performed on the Luma component only (Y)
     */
    {AMF_PA_ACTIVITY_Y, "Luma (Y) component only",
        "y"},

    /**
     * GstAmfEncPAActivityType::yuv:
     *
     * Activity analysis is performed on both Luma and Chroma components (YUV)
     */
    {AMF_PA_ACTIVITY_YUV, "Luma and Chroma components (YUV)", "yuv"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_activity_type)) {
    GType type =
        g_enum_register_static ("GstAmfEncPAActivityType", activity_types);
    g_once_init_leave (&pa_activity_type, type);
  }

  return pa_activity_type;
}

/**
 * GstAmfEncPASceneChangeDetectionSensitivity:
 *
 * Sensitivity of scene change detection. The higher the sensitivity, the more
 * restrictive it is to detect a scene change. This parameter takes effect
 * only when AMF_PA_LOOKAHEAH_BUFFER_DEPTH is set to 0.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_scene_change_detection_sensitivity_get_type (void)
{
  static GType pa_scene_change_detection_sensitivity = 0;
  static const GEnumValue sensitivity_types[] = {
    /**
     * GstAmfEncPASceneChangeDetectionSensitivity::low:
     *
     * Low sensitivity
     */
    {AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY_LOW, "Low", "low"},

    /**
     * GstAmfEncPASceneChangeDetectionSensitivity::medium:
     *
     * Medium sensitivity
     */
    {AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY_MEDIUM, "Medium", "medium"},

    /**
     * GstAmfEncPASceneChangeDetectionSensitivity::high:
     *
     * High sensitivity
     */
    {AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY_HIGH, "High", "high"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_scene_change_detection_sensitivity)) {
    GType type =
        g_enum_register_static
        ("GstAmfEncPASceneChangeDetectionSensitivity", sensitivity_types);
    g_once_init_leave (&pa_scene_change_detection_sensitivity, type);
  }

  return pa_scene_change_detection_sensitivity;
}

/**
 * GstAmfEncPAStaticSceneDetectionSensitivity:
 *
 * Sensitivity of static scene detection. The higher the sensitivity, the more
 * restrictive it is to detect a static scene.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_static_scene_detection_sensitivity_get_type (void)
{
  static GType pa_static_scene_detection_sensitivity = 0;
  static const GEnumValue sensitivity_types[] = {
    /**
     * GstAmfEncPAStaticSceneDetectionSensitivity::low:
     *
     * Low sensitivity
     */
    {AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY_LOW, "Low", "low"},

    /**
     * GstAmfEncPAStaticSceneDetectionSensitivity::medium:
     *
     * Medium sensitivity
     */
    {AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY_MEDIUM, "Medium", "medium"},

    /**
     * GstAmfEncPAStaticSceneDetectionSensitivity::high:
     *
     * High sensitivity
     */
    {AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY_HIGH, "High", "high"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_static_scene_detection_sensitivity)) {
    GType type =
        g_enum_register_static
        ("GstAmfEncPAStaticSceneDetectionSensitivity", sensitivity_types);
    g_once_init_leave (&pa_static_scene_detection_sensitivity, type);
  }

  return pa_static_scene_detection_sensitivity;
}

/**
 * GstAmfEncPACAQStrength:
 *
 * Content Adaptive Quantization strength. Stronger CAQ strength means larger
 * variation in block level QP assignment.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_caq_strength_get_type (void)
{
  static GType pa_caq_strength = 0;
  static const GEnumValue strength_types[] = {
    /**
     * GstAmfEncPACAQStrength::low:
     *
     * Low strength
     */
    {AMF_PA_CAQ_STRENGTH_LOW, "Low", "low"},

    /**
     * GstAmfEncPACAQStrength::medium:
     *
     * Medium strength
     */
    {AMF_PA_CAQ_STRENGTH_MEDIUM, "Medium", "medium"},

    /**
     * GstAmfEncPACAQStrength::high:
     *
     * High strength
     */
    {AMF_PA_CAQ_STRENGTH_HIGH, "High", "high"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_caq_strength)) {
    GType type =
        g_enum_register_static ("GstAmfEncPACAQStrength", strength_types);
    g_once_init_leave (&pa_caq_strength, type);
  }

  return pa_caq_strength;
}

/**
 * GstAmfEncPAPAQMode:
 *
 * Sets the perceptual adaptive quantization mode.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_paq_mode_get_type (void)
{
  static GType pa_paq_mode = 0;
  static const GEnumValue paq_modes[] = {
    /**
     * GstAmfEncPAPAQMode::none:
     *
     * No perceptual adaptive quantization
     */
    {AMF_PA_PAQ_MODE_NONE, "None", "none"},

    /**
     * GstAmfEncPAPAQMode::caq:
     *
     * Content Adaptive Quantization (CAQ) mode
     */
    {AMF_PA_PAQ_MODE_CAQ, "Content Adaptive Quantization (CAQ) mode", "caq"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_paq_mode)) {
    GType type = g_enum_register_static ("GstAmfEncPAPAQMode", paq_modes);
    g_once_init_leave (&pa_paq_mode, type);
  }

  return pa_paq_mode;
}

/**
 * GstAmfEncPATAQMode:
 *
 * Sets the temporal adaptive quantization mode. MODE_1 is suitable for non-gaming
 * applications whereas MODE_2 is suitable for gaming applications.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_taq_mode_get_type (void)
{
  static GType pa_taq_mode = 0;
  static const GEnumValue taq_modes[] = {
    /**
     * GstAmfEncPATAQMode::none:
     *
     * No temporal adaptive quantization
     */
    {AMF_PA_TAQ_MODE_NONE, "None", "none"},

    /**
     * GstAmfEncPATAQMode::mode1:
     *
     * MODE_1 is suitable for non-gaming applications
     */
    {AMF_PA_TAQ_MODE_1, "Mode_1 is suitable for non-gaming applications",
        "mode1"},

    /**
     * GstAmfEncPATAQMode::mode2:
     *
     * MODE_2 is suitable for for gaming applications
     */
    {AMF_PA_TAQ_MODE_2, "Mode_2 is suitable for gaming applications", "mode2"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_taq_mode)) {
    GType type = g_enum_register_static ("GstAmfEncPATAQMode", taq_modes);
    g_once_init_leave (&pa_taq_mode, type);
  }

  return pa_taq_mode;
}

/**
 * GstAmfEncPAHQMBMode:
 *
 * Sets the PA high motion quality boost (HQMB) mode to help the encoder in motion search.
 *
 * Since: 1.24
 */
GType
gst_amf_enc_pa_hmbq_mode_get_type (void)
{
  static GType pa_hmbq_mode = 0;
  static const GEnumValue hmbq_modes[] = {
    /**
     * GstAmfEncPAHQMBMode::none:
     *
     * No high motion quality boost
     */
    {AMF_PA_HIGH_MOTION_QUALITY_BOOST_MODE_NONE, "None", "none"},

    /**
     * GstAmfEncPAHQMBMode::auto:
     *
     * Automatic mode
     */
    {AMF_PA_HIGH_MOTION_QUALITY_BOOST_MODE_AUTO, "Auto", "auto"},
    {0, nullptr, nullptr}
  };

  if (g_once_init_enter (&pa_hmbq_mode)) {
    GType type = g_enum_register_static ("GstAmfEncPAHQMBMode", hmbq_modes);
    g_once_init_leave (&pa_hmbq_mode, type);
  }

  return pa_hmbq_mode;
}

GST_DEBUG_CATEGORY_STATIC (gst_amf_encoder_debug);
#define GST_CAT_DEFAULT gst_amf_encoder_debug

#ifdef G_OS_WIN32
static GUID AMFTextureArrayIndexGUID = { 0x28115527, 0xe7c3, 0x4b66, 0x99, 0xd3,
  0x4f, 0x2a, 0xe6, 0xb4, 0x7f, 0xaf
};
#endif // G_OS_WIN32

#define GST_AMF_BUFFER_PROP L"GstAmfFrameData"

#define GST_AMF_ENCODER_FLOW_TRY_AGAIN GST_FLOW_CUSTOM_SUCCESS_1

typedef struct
{
  GstBuffer *buffer;
  GstMapInfo info;
} GstAmfEncoderFrameData;

/* *INDENT-OFF* */
struct _GstAmfEncoderPrivate
{
  const wchar_t *codec_id = nullptr;

  /* See GstAmfApiState (gstamfutils.h). Dispatch reads api.active,
   * never api.configured. */
  GstAmfApiState api;
#ifdef G_OS_WIN32
  GstAmfD3DPrivate d3d;
#endif
#ifdef HAVE_GST_VULKAN
  GstAmfVkPrivate vk = { };
#endif
  AMFContext *context = nullptr;
  AMFComponent *comp = nullptr;
  GstBufferPool *internal_pool = nullptr;

  GstVideoCodecState *input_state = nullptr;

  /* High precision clock */
  guint timer_resolution = 0;

  std::queue <GstClockTime> timestamp_queue;
  GstClockTime dts_offset = 0;
  GstClockTime last_dts = GST_CLOCK_TIME_NONE;
};
/* *INDENT-ON* */

#define gst_amf_encoder_parent_class parent_class
G_DEFINE_ABSTRACT_TYPE (GstAmfEncoder, gst_amf_encoder, GST_TYPE_VIDEO_ENCODER);

static void gst_amf_encoder_dispose (GObject * object);
static void gst_amf_encoder_finalize (GObject * object);
static void gst_amf_encoder_set_context (GstElement * element,
    GstContext * context);
static GstCaps *gst_amf_encoder_getcaps (GstVideoEncoder * encoder,
    GstCaps * filter);
static gboolean gst_amf_encoder_open (GstVideoEncoder * encoder);
static gboolean gst_amf_encoder_stop (GstVideoEncoder * encoder);
static gboolean gst_amf_encoder_close (GstVideoEncoder * encoder);
static gboolean gst_amf_encoder_set_format (GstVideoEncoder * encoder,
    GstVideoCodecState * state);
static GstFlowReturn gst_amf_encoder_handle_frame (GstVideoEncoder * encoder,
    GstVideoCodecFrame * frame);
static GstFlowReturn gst_amf_encoder_finish (GstVideoEncoder * encoder);
static gboolean gst_amf_encoder_flush (GstVideoEncoder * encoder);
static gboolean gst_amf_encoder_sink_query (GstVideoEncoder * encoder,
    GstQuery * query);
static gboolean gst_amf_encoder_src_query (GstVideoEncoder * encoder,
    GstQuery * query);
static gboolean gst_amf_encoder_propose_allocation (GstVideoEncoder * encoder,
    GstQuery * query);

static void
gst_amf_encoder_class_init (GstAmfEncoderClass * klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
  GstVideoEncoderClass *videoenc_class = GST_VIDEO_ENCODER_CLASS (klass);

  object_class->dispose = gst_amf_encoder_dispose;
  object_class->finalize = gst_amf_encoder_finalize;

  element_class->set_context = GST_DEBUG_FUNCPTR (gst_amf_encoder_set_context);

  videoenc_class->getcaps = GST_DEBUG_FUNCPTR (gst_amf_encoder_getcaps);
  videoenc_class->open = GST_DEBUG_FUNCPTR (gst_amf_encoder_open);
  videoenc_class->stop = GST_DEBUG_FUNCPTR (gst_amf_encoder_stop);
  videoenc_class->close = GST_DEBUG_FUNCPTR (gst_amf_encoder_close);
  videoenc_class->set_format = GST_DEBUG_FUNCPTR (gst_amf_encoder_set_format);
  videoenc_class->handle_frame =
      GST_DEBUG_FUNCPTR (gst_amf_encoder_handle_frame);
  videoenc_class->finish = GST_DEBUG_FUNCPTR (gst_amf_encoder_finish);
  videoenc_class->flush = GST_DEBUG_FUNCPTR (gst_amf_encoder_flush);
  videoenc_class->sink_query = GST_DEBUG_FUNCPTR (gst_amf_encoder_sink_query);
  videoenc_class->src_query = GST_DEBUG_FUNCPTR (gst_amf_encoder_src_query);
  videoenc_class->propose_allocation =
      GST_DEBUG_FUNCPTR (gst_amf_encoder_propose_allocation);

  GST_DEBUG_CATEGORY_INIT (gst_amf_encoder_debug,
      "amfencoder", 0, "amfencoder");

  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENCODER, (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENC_PA_ACTIVITY_TYPE,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api
      (GST_TYPE_AMF_ENC_PA_SCENE_CHANGE_DETECTION_SENSITIVITY,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api
      (GST_TYPE_AMF_ENC_PA_STATIC_SCENE_DETECTION_SENSITIVITY,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENC_PA_CAQ_STRENGTH,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENC_PA_PAQ_MODE,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENC_PA_TAQ_MODE,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_AMF_ENC_PA_HQMB_MODE,
      (GstPluginAPIFlags) 0);
}

static void
gst_amf_encoder_init (GstAmfEncoder * self)
{
  GstAmfEncoderPrivate *priv;
  priv = self->priv = new GstAmfEncoderPrivate ();
  gst_amf_api_state_init (&priv->api);
#ifdef G_OS_WIN32
  gst_amf_d3d_private_init (&priv->d3d);
#endif
#ifdef HAVE_GST_VULKAN
  gst_amf_vk_private_init (&priv->vk);
  gst_amf_vk_attach_requested_extensions_context (GST_ELEMENT (self));
#endif

  gst_video_encoder_set_min_pts (GST_VIDEO_ENCODER (self),
      GST_SECOND * 60 * 60 * 1000);

#ifdef G_OS_WIN32
  TIMECAPS time_caps;
  if (timeGetDevCaps (&time_caps, sizeof (TIMECAPS)) == TIMERR_NOERROR) {
    guint resolution;
    MMRESULT ret;

    resolution = MIN (MAX (time_caps.wPeriodMin, 1), time_caps.wPeriodMax);
    ret = timeBeginPeriod (resolution);
    if (ret == TIMERR_NOERROR)
      priv->timer_resolution = resolution;
  }
#else
  timespec resolution;
  if (clock_getres (CLOCK_MONOTONIC, &resolution) == 0) {
    priv->timer_resolution = resolution.tv_nsec / 1000000;
  }
#endif
}

static void
gst_amf_encoder_dispose (GObject * object)
{
#ifdef G_OS_WIN32
  GstAmfEncoder *self = GST_AMF_ENCODER (object);
  GstAmfEncoderPrivate *priv = self->priv;
  gst_amf_d3d_private_clear (&priv->d3d);
#endif
  G_OBJECT_CLASS (parent_class)->dispose (object);
}

static void
gst_amf_encoder_finalize (GObject * object)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (object);
  GstAmfEncoderPrivate *priv = self->priv;

#ifdef G_OS_WIN32
  if (priv->timer_resolution)
    timeEndPeriod (priv->timer_resolution);
#endif

  delete priv;

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_amf_encoder_set_context (GstElement * element, GstContext * context)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (element);
  GstAmfEncoderPrivate *priv = self->priv;

#ifdef G_OS_WIN32
  gst_amf_d3d_set_context (element, context, priv->api.active, &priv->d3d);
#endif
#ifdef HAVE_GST_VULKAN
  gst_amf_vk_set_context (element, context, &priv->vk);
#endif

  GST_ELEMENT_CLASS (parent_class)->set_context (element, context);
}

/* Encoder-side equivalent of GstAmfBaseFilter's transform_caps: without
 * this, a peer could negotiate the "wrong" API's memory feature
 * regardless of api.configured, silently defeating zero-copy (see
 * gst_amf_check_caps_api_mismatch()). */
static GstCaps *
gst_amf_encoder_getcaps (GstVideoEncoder * encoder, GstCaps * filter)
{
  GstCaps *caps = gst_video_encoder_proxy_getcaps (encoder, nullptr, filter);

#if (defined(G_OS_WIN32) && defined(HAVE_GST_D3D12)) || defined(HAVE_GST_VULKAN)
  {
    GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
    GstAmfEncoderPrivate *priv = self->priv;
    GstCaps *filtered = gst_amf_filter_caps_by_api (caps,
        priv->api.configured);

    gst_caps_unref (caps);
    caps = filtered;
  }
#endif

  return caps;
}

/* Opens the D3D backend (unless api=vulkan) and Vulkan on one shared
 * AMFContext. With api=auto, set_format() picks the active one from caps. */
static gboolean
gst_amf_encoder_open (GstVideoEncoder * encoder)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderPrivate *priv = self->priv;

  if (!gst_amf_context_new (GST_ELEMENT (self), &priv->context))
    return FALSE;

#ifdef G_OS_WIN32
  if (priv->api.configured != GST_AMF_API_VULKAN &&
      !gst_amf_d3d_open_context (GST_ELEMENT (self), priv->api.configured,
          &priv->d3d, priv->context)) {
    priv->context->Release ();
    priv->context = nullptr;
    return FALSE;
  }
#endif

#ifdef HAVE_GST_VULKAN
  /* Share the GStreamer Vulkan device with AMF. vk.amf_device stays NULL if
   * AMF can't import it, then only host paths are used. */
  if (!gst_amf_vk_open_context (&priv->vk, GST_ELEMENT (self), priv->context)) {
#ifdef G_OS_WIN32
    if (priv->api.configured == GST_AMF_API_VULKAN) {
      priv->context->Release ();
      priv->context = nullptr;
      return FALSE;
    }
    /* Vulkan is optional when D3D is available. */
    GST_INFO_OBJECT (self,
        "Vulkan backend unavailable, continuing with D3D only");
#else
    /* Vulkan is the only backend off Windows. */
    priv->context->Release ();
    priv->context = nullptr;
    return FALSE;
#endif /* G_OS_WIN32 */
  }
#elif defined(G_OS_WIN32)
  if (priv->api.configured == GST_AMF_API_VULKAN) {
    GST_ERROR_OBJECT (self, "Vulkan API requested but Vulkan support is not "
        "built in");
    priv->context->Release ();
    priv->context = nullptr;
    return FALSE;
  }
#endif /* HAVE_GST_VULKAN */

  return TRUE;
}

static gboolean
gst_amf_encoder_reset (GstAmfEncoder * self)
{
  GstAmfEncoderPrivate *priv = self->priv;

  GST_LOG_OBJECT (self, "Reset");

  if (priv->internal_pool) {
    gst_buffer_pool_set_active (priv->internal_pool, FALSE);
    gst_clear_object (&priv->internal_pool);
  }

  if (priv->comp) {
    priv->comp->Terminate ();
    priv->comp->Release ();
    priv->comp = nullptr;
  }

  std::queue < GstClockTime > empty_queue;
  std::swap (priv->timestamp_queue, empty_queue);

  priv->dts_offset = 0;
  priv->last_dts = GST_CLOCK_TIME_NONE;

  return TRUE;
}

static GstFlowReturn
gst_amf_encoder_process_output (GstAmfEncoder * self, AMFBuffer * buffer)
{
  GstAmfEncoderPrivate *priv = self->priv;
  GstAmfEncoderClass *klass = GST_AMF_ENCODER_GET_CLASS (self);
  GstVideoEncoder *venc = GST_VIDEO_ENCODER_CAST (self);
  AMF_RESULT result;
  GstVideoCodecFrame *frame = nullptr;
  GstBuffer *output_buffer;
  gboolean sync_point = FALSE;

  GST_TRACE_OBJECT (self, "Process output");

  if (buffer->HasProperty (GST_AMF_BUFFER_PROP)) {
    AMFInterfacePtr iface;
    result = buffer->GetProperty (GST_AMF_BUFFER_PROP, &iface);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self, "Failed to get prop buffer, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    } else {
      AMFBufferPtr prop_buffer = AMFBufferPtr (iface);
      if (prop_buffer) {
        guint32 system_frame_number = *((guint32 *) prop_buffer->GetNative ());
        frame = gst_video_encoder_get_frame (venc, system_frame_number);
      }
    }
  } else {
    GST_WARNING_OBJECT (self, "AMFData does not hold user data");
  }

  if (!frame) {
    GST_WARNING_OBJECT (self, "Failed to get find associated codec frame");
    frame = gst_video_encoder_get_oldest_frame (venc);
  }

  output_buffer = klass->create_output_buffer (self, buffer, &sync_point);

  if (!output_buffer) {
    GST_WARNING_OBJECT (self, "Empty output buffer");
    return GST_FLOW_OK;
  }

  GST_BUFFER_FLAG_SET (output_buffer, GST_BUFFER_FLAG_MARKER);

  if (frame) {
    GstClockTime dts = GST_CLOCK_TIME_NONE;

    if (GST_CLOCK_TIME_IS_VALID (frame->pts) && !priv->timestamp_queue.empty ()) {
      dts = priv->timestamp_queue.front ();
      priv->timestamp_queue.pop ();

      if (priv->dts_offset > 0)
        dts -= priv->dts_offset;

      if (!GST_CLOCK_TIME_IS_VALID (priv->last_dts)) {
        dts = MIN (dts, frame->pts);
        priv->last_dts = dts;
      } else {
        dts = MAX (priv->last_dts, dts);
        dts = MIN (dts, frame->pts);
        priv->last_dts = dts;
      }
    }

    frame->dts = dts;
    frame->output_buffer = output_buffer;

    if (sync_point)
      GST_VIDEO_CODEC_FRAME_SET_SYNC_POINT (frame);
  } else {
    GstClockTime pts = buffer->GetPts () * 100;

    GST_BUFFER_PTS (output_buffer) = pts;

    if (!sync_point)
      GST_BUFFER_FLAG_SET (output_buffer, GST_BUFFER_FLAG_DELTA_UNIT);

    return gst_pad_push (GST_VIDEO_ENCODER_SRC_PAD (self), output_buffer);
  }

  gst_video_codec_frame_set_user_data (frame, nullptr, nullptr);

  return gst_video_encoder_finish_frame (venc, frame);
}

static AMF_RESULT
gst_amf_encoder_query_output (GstAmfEncoder * self, AMFBuffer ** buffer)
{
  GstAmfEncoderPrivate *priv = self->priv;
  AMF_RESULT result;
  AMFDataPtr data;
  AMFBufferPtr buf;

  result = priv->comp->QueryOutput (&data);
  if (result != AMF_OK)
    return result;

  if (!data) {
    GST_LOG_OBJECT (self, "Empty data");
    return AMF_REPEAT;
  }

  buf = AMFBufferPtr (data);
  if (!buf) {
    GST_ERROR_OBJECT (self, "Failed to convert data to buffer");
    return AMF_NO_INTERFACE;
  }

  *buffer = buf.Detach ();

  return AMF_OK;
}

static GstFlowReturn
gst_amf_encoder_try_output (GstAmfEncoder * self, gboolean do_wait)
{
  GstFlowReturn ret = GST_FLOW_OK;

  do {
    AMFBufferPtr buffer;
    AMF_RESULT result = gst_amf_encoder_query_output (self, &buffer);

    if (buffer) {
      ret = gst_amf_encoder_process_output (self, buffer.GetPtr ());
      if (ret != GST_FLOW_OK) {
        GST_INFO_OBJECT (self, "Process output returned %s",
            gst_flow_get_name (ret));
      }
    } else if (result == AMF_REPEAT || result == AMF_OK) {
      GST_TRACE_OBJECT (self, "Output is not ready, do_wait %d", do_wait);
      if (do_wait) {
        g_usleep (1000);
      } else {
        ret = GST_AMF_ENCODER_FLOW_TRY_AGAIN;
      }
    } else if (result == AMF_EOF) {
      GST_DEBUG_OBJECT (self, "Output queue is drained");
      ret = GST_VIDEO_ENCODER_FLOW_NEED_DATA;
    } else {
      GST_ERROR_OBJECT (self, "query output returned %" GST_AMF_RESULT_FORMAT,
          GST_AMF_RESULT_ARGS (result));
      ret = GST_FLOW_ERROR;
    }
  } while (ret == GST_FLOW_OK);

  return ret;
}

static gboolean
gst_amf_encoder_drain (GstAmfEncoder * self, gboolean flushing)
{
  GstAmfEncoderPrivate *priv = self->priv;
  AMF_RESULT result;

  if (!priv->comp)
    return TRUE;

  GST_DEBUG_OBJECT (self, "%s", flushing ? "Flush" : "Drain");
  if (flushing)
    goto done;

  result = priv->comp->Drain ();
  if (result != AMF_OK) {
    GST_WARNING_OBJECT (self, "Drain returned %" GST_AMF_RESULT_FORMAT,
        GST_AMF_RESULT_ARGS (result));
    goto done;
  }

  gst_amf_encoder_try_output (self, TRUE);

done:
  gst_amf_encoder_reset (self);

  return TRUE;
}

static gboolean
gst_amf_encoder_stop (GstVideoEncoder * encoder)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderPrivate *priv = self->priv;

  GST_DEBUG_OBJECT (self, "Stop");

  gst_amf_encoder_drain (self, TRUE);

  g_clear_pointer (&priv->input_state, gst_video_codec_state_unref);

  return TRUE;
}

static gboolean
gst_amf_encoder_close (GstVideoEncoder * encoder)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderPrivate *priv = self->priv;

  GST_DEBUG_OBJECT (self, "Close");

#ifdef HAVE_GST_VULKAN
  /* In-flight input copies still hold AMF surfaces; drain them before the
   * context goes away. */
  if (priv->vk.input_exec)
    gst_vulkan_operation_wait (priv->vk.input_exec);
#endif

  if (priv->context) {
    priv->context->Terminate ();
    priv->context->Release ();
    priv->context = nullptr;
  }

#ifdef G_OS_WIN32
  gst_amf_d3d_private_clear (&priv->d3d);
#endif
#ifdef HAVE_GST_VULKAN
  gst_amf_vk_private_clear (&priv->vk);
#endif

  return TRUE;
}

#ifdef G_OS_WIN32
/* D3D11/D3D12 pool used to copy input that AMF can't import directly. */
static gboolean
gst_amf_encoder_prepare_internal_pool (GstAmfEncoder * self)
{
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoInfo *info = &priv->input_state->info;
  GstCaps *caps = priv->input_state->caps;

  if (priv->internal_pool) {
    gst_buffer_pool_set_active (priv->internal_pool, FALSE);
    gst_clear_object (&priv->internal_pool);
  }

#ifdef HAVE_GST_D3D12
  if (priv->api.active == GST_AMF_API_D3D12) {
    priv->internal_pool = gst_amf_d3d12_pool_new (priv->d3d.d3d12_device,
        caps, info, D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS,
        D3D12_HEAP_FLAG_SHARED, nullptr, TRUE);
  } else
#endif
  {
    priv->internal_pool = gst_amf_d3d11_pool_new (priv->d3d.d3d11_device,
        caps, info, D3D11_BIND_SHADER_RESOURCE, D3D11_RESOURCE_MISC_SHARED,
        nullptr, TRUE);
  }

  if (!priv->internal_pool) {
    GST_ERROR_OBJECT (self, "Failed to set up internal pool");
    return FALSE;
  }

  return TRUE;
}
#endif /* G_OS_WIN32 */

static gboolean
gst_amf_encoder_open_component (GstAmfEncoder * self)
{
  GstAmfEncoderClass *klass = GST_AMF_ENCODER_GET_CLASS (self);
  GstAmfEncoderPrivate *priv = self->priv;
  AMFFactory *factory = (AMFFactory *) gst_amf_get_factory ();
  AMFComponentPtr comp;
  AMF_RESULT result;
  guint num_reorder_frames = 0;

  gst_amf_encoder_drain (self, FALSE);

#ifdef G_OS_WIN32
  if (priv->api.active != GST_AMF_API_VULKAN
      && !gst_amf_encoder_prepare_internal_pool (self))
    return FALSE;
#endif

  result = factory->CreateComponent (priv->context, priv->codec_id, &comp);
  if (result != AMF_OK) {
    GST_ERROR_OBJECT (self, "Failed to create component, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    return FALSE;
  }

  if (!klass->set_format (self, priv->input_state, comp.GetPtr (),
          &num_reorder_frames)) {
    GST_ERROR_OBJECT (self, "Failed to set format");
    return FALSE;
  }

  if (!klass->set_output_state (self, priv->input_state, comp.GetPtr ())) {
    GST_ERROR_OBJECT (self, "Failed to set output state");
    return FALSE;
  }

  priv->comp = comp.Detach ();

  if (num_reorder_frames > 0) {
    gint fps_n = 25;
    gint fps_d = 1;

    if (priv->input_state->info.fps_n > 0 && priv->input_state->info.fps_d > 0) {
      fps_n = priv->input_state->info.fps_n;
      fps_d = priv->input_state->info.fps_d;
    }

    priv->dts_offset = gst_util_uint64_scale (GST_SECOND, fps_d, fps_n) *
        num_reorder_frames;
  }

  return TRUE;
}

static gboolean
gst_amf_encoder_set_format (GstVideoEncoder * encoder,
    GstVideoCodecState * state)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderPrivate *priv = self->priv;

  g_clear_pointer (&priv->input_state, gst_video_codec_state_unref);
  priv->input_state = gst_video_codec_state_ref (state);

  if (priv->api.configured == GST_AMF_API_AUTO) {
    /* All backends were opened in open(), pick the one matching the caps. */
    gst_amf_resolve_active_api_from_caps (&priv->api, state->caps);
  }

  gst_amf_check_caps_api_mismatch (GST_ELEMENT (self), &priv->api,
      state->caps, nullptr);

  return gst_amf_encoder_open_component (self);
}

#ifdef G_OS_WIN32
static GstBuffer *
gst_amf_encoder_upload_sysmem (GstAmfEncoder * self, GstBuffer * src_buf,
    const GstVideoInfo * info)
{
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoFrame src_frame, dst_frame;
  GstBuffer *dst_buf;
  GstFlowReturn ret;

  GST_TRACE_OBJECT (self, "Uploading sysmem buffer");

  ret = gst_buffer_pool_acquire_buffer (priv->internal_pool, &dst_buf, nullptr);
  if (ret != GST_FLOW_OK) {
    GST_ERROR_OBJECT (self, "Failed to acquire buffer");
    return nullptr;
  }

  if (!gst_video_frame_map (&src_frame, info, src_buf, GST_MAP_READ)) {
    GST_WARNING ("Failed to map src frame");
    gst_buffer_unref (dst_buf);
    return nullptr;
  }

  if (!gst_video_frame_map (&dst_frame, info, dst_buf, GST_MAP_WRITE)) {
    GST_WARNING ("Failed to map src frame");
    gst_video_frame_unmap (&src_frame);
    gst_buffer_unref (dst_buf);
    return nullptr;
  }

  for (guint i = 0; i < GST_VIDEO_FRAME_N_PLANES (&src_frame); i++) {
    guint src_width_in_bytes, src_height;
    guint dst_width_in_bytes, dst_height;
    guint width_in_bytes, height;
    guint src_stride, dst_stride;
    guint8 *src_data, *dst_data;

    src_width_in_bytes = GST_VIDEO_FRAME_COMP_WIDTH (&src_frame, i) *
        GST_VIDEO_FRAME_COMP_PSTRIDE (&src_frame, i);
    src_height = GST_VIDEO_FRAME_COMP_HEIGHT (&src_frame, i);
    src_stride = GST_VIDEO_FRAME_COMP_STRIDE (&src_frame, i);

    dst_width_in_bytes = GST_VIDEO_FRAME_COMP_WIDTH (&dst_frame, i) *
        GST_VIDEO_FRAME_COMP_PSTRIDE (&src_frame, i);
    dst_height = GST_VIDEO_FRAME_COMP_HEIGHT (&src_frame, i);
    dst_stride = GST_VIDEO_FRAME_COMP_STRIDE (&dst_frame, i);

    width_in_bytes = MIN (src_width_in_bytes, dst_width_in_bytes);
    height = MIN (src_height, dst_height);

    src_data = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&src_frame, i);
    dst_data = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&dst_frame, i);

    for (guint j = 0; j < height; j++) {
      memcpy (dst_data, src_data, width_in_bytes);
      dst_data += dst_stride;
      src_data += src_stride;
    }
  }

  gst_video_frame_unmap (&dst_frame);
  gst_video_frame_unmap (&src_frame);

  return dst_buf;
}

static GstBuffer *
gst_amf_encoder_upload_buffer_d3d11 (GstAmfEncoder * self, GstBuffer * buffer)
{
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoInfo *info = &priv->input_state->info;
  GstBuffer *ret;

  if (gst_amf_d3d11_get_input_buffer (GST_ELEMENT (self), &priv->d3d,
          priv->internal_pool, buffer, &ret)) {
    return ret;
  }

  return gst_amf_encoder_upload_sysmem (self, buffer, info);
}

#ifdef HAVE_GST_D3D12
static GstBuffer *
gst_amf_encoder_upload_buffer_d3d12 (GstAmfEncoder * self, GstBuffer * buffer)
{
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoInfo *info = &priv->input_state->info;
  GstBuffer *ret;

  if (gst_amf_d3d12_get_input_buffer (GST_ELEMENT (self), &priv->d3d,
          priv->context, info, priv->internal_pool, buffer, &ret)) {
    return ret;
  }

  /* Not usable D3D12 memory (system memory, cross-API D3D11 buffer while
   * api=d3d12, or different GPU). D3D11<->D3D12 zero-copy interop is out
   * of scope for now; CPU-copy fallback keeps this correct. */
  return gst_amf_encoder_upload_sysmem (self, buffer, info);
}
#endif /* HAVE_GST_D3D12 */
#endif // G_OS_WIN32

static AMF_SURFACE_FORMAT
gst_amf_encoder_get_amf_surface_format (const GstVideoInfo * info)
{
  switch (GST_VIDEO_INFO_FORMAT (info)) {
    case GST_VIDEO_FORMAT_NV12:
      return AMF_SURFACE_NV12;
    case GST_VIDEO_FORMAT_P010_10LE:
      return AMF_SURFACE_P010;
    default:
      break;
  }

  return AMF_SURFACE_UNKNOWN;
}


static void
gst_amf_frame_data_free (GstAmfEncoderFrameData * data)
{
  if (!data)
    return;

  if (data->info.data)
    gst_buffer_unmap (data->buffer, &data->info);
  gst_buffer_unref (data->buffer);
  g_free (data);
}

static GstFlowReturn
gst_amf_encoder_submit_input (GstAmfEncoder * self, GstVideoCodecFrame * frame,
    AMFSurface * surface)
{
  GstAmfEncoderPrivate *priv = self->priv;
  AMF_RESULT result;
  GstFlowReturn ret = GST_FLOW_OK;

  do {
    result = priv->comp->SubmitInput (surface);
    if (result == AMF_OK || result == AMF_NEED_MORE_INPUT) {
      GST_TRACE_OBJECT (self, "SubmitInput returned %" GST_AMF_RESULT_FORMAT,
          GST_AMF_RESULT_ARGS (result));
      ret = GST_FLOW_OK;
      if (GST_CLOCK_TIME_IS_VALID (frame->pts))
        priv->timestamp_queue.push (frame->pts);
      break;
    }

    if (result != AMF_INPUT_FULL) {
      GST_ERROR_OBJECT (self, "SubmitInput returned %" GST_AMF_RESULT_FORMAT,
          GST_AMF_RESULT_ARGS (result));
      ret = GST_FLOW_ERROR;
      break;
    }

    /* When submit queue is full, QueryInput() that returns no buffer MUST be
     * followed by another SubmitInput(), otherwise no buffer will ever get
     * returned. Therefore we're passing FALSE as do_wait here. */
    ret = gst_amf_encoder_try_output (self, FALSE);
    if (ret == GST_AMF_ENCODER_FLOW_TRY_AGAIN) {
      g_usleep (1000);
    } else if (ret != GST_FLOW_OK) {
      GST_INFO_OBJECT (self, "Try output returned %s", gst_flow_get_name (ret));
      break;
    }
  } while (TRUE);

  return ret;
}

static AMF_RESULT
gst_amf_encoder_create_surface_from_frame_data (GstAmfEncoder * self,
    GstAmfEncoderFrameData * frame_data, AMFSurfacePtr & surface)
{
  GstAmfEncoderPrivate *priv = self->priv;
  const GstVideoInfo *info = &priv->input_state->info;
  GstBuffer *buffer = frame_data->buffer;

#ifdef G_OS_WIN32
#ifdef HAVE_GST_D3D12
  if (priv->api.active == GST_AMF_API_D3D12) {
    /* The D3D12 internal/upload pool (gst_amf_encoder_prepare_internal_pool)
     * always shapes resources as single-texture, non-array buffers, so
     * unlike the DX11 branch below there is no subresource-array index to
     * stash via SetPrivateData here. Any pending-fence wait for a zero-copy
     * passthrough buffer already happened inside
     * gst_amf_d3d12_get_input_buffer() (called from
     * gst_amf_encoder_upload_buffer_d3d12() to produce this buffer) */
    ID3D12Resource *resource = (ID3D12Resource *) frame_data->info.data;

    return AMFContext2Ptr (priv->
        context)->CreateSurfaceFromDX12Native (resource, &surface, nullptr);
  }
#endif
  if (priv->api.active == GST_AMF_API_D3D11) {
    guint subresource_index = GPOINTER_TO_UINT (frame_data->info.user_data[0]);
    GstD3D11Device *device = priv->d3d.d3d11_device;
    ID3D11Texture2D *texture;

    gst_d3d11_device_lock (device);
    texture = (ID3D11Texture2D *) frame_data->info.data;
    texture->SetPrivateData (AMFTextureArrayIndexGUID,
        sizeof (guint), &subresource_index);
    AMF_RESULT result = priv->context->CreateSurfaceFromDX11Native (texture,
        &surface, nullptr);
    gst_d3d11_device_unlock (device);

    return result;
  }
#endif /* G_OS_WIN32 */
#ifdef HAVE_GST_VULKAN
  /* Vulkan import or GPU copy. */
  if (gst_amf_vk_create_input_surface (GST_ELEMENT (self), priv->context,
          &priv->vk, priv->api.active, info,
          gst_amf_encoder_get_amf_surface_format (info), buffer,
          &surface) == AMF_OK)
    return AMF_OK;
#endif

  /* Host memory path, works with any backend. */
  {
    AMF_SURFACE_FORMAT amf_fmt = gst_amf_encoder_get_amf_surface_format (info);

    /* Try to use the host memory without a copy (kept mapped in
     * frame_data->info), else copy it. */
    if (gst_amf_surface_from_host_native (GST_ELEMENT (self), priv->context,
            buffer, info, amf_fmt, &frame_data->info, &surface) == AMF_OK)
      return AMF_OK;

    return gst_amf_surface_from_host_copy (GST_ELEMENT (self),
        priv->context, buffer, info, amf_fmt, &surface);
  }
}

static GstFlowReturn
gst_amf_encoder_handle_frame (GstVideoEncoder * encoder,
    GstVideoCodecFrame * frame)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderClass *klass = GST_AMF_ENCODER_GET_CLASS (self);
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoInfo *info = &priv->input_state->info;
  GstBuffer *buffer;
  AMFBufferPtr user_data;
  AMFSurfacePtr surface;
  AMF_RESULT result;
  guint32 *system_frame_number;
  GstAmfEncoderFrameData *frame_data;
  gboolean need_reconfigure;
  GstFlowReturn ret;

  if (!priv->comp && !gst_amf_encoder_open_component (self)) {
    GST_ERROR_OBJECT (self, "Encoder object was not configured");
    goto error;
  }

  need_reconfigure = klass->check_reconfigure (self);
  if (need_reconfigure && !gst_amf_encoder_open_component (self)) {
    GST_ERROR_OBJECT (self, "Failed to reconfigure encoder");
    goto error;
  }

  result = priv->context->AllocBuffer (AMF_MEMORY_HOST,
      sizeof (guint32), &user_data);
  if (result != AMF_OK) {
    GST_ERROR_OBJECT (self, "Failed to allocate user data buffer, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    goto error;
  }

  system_frame_number = (guint32 *) user_data->GetNative ();
  *system_frame_number = frame->system_frame_number;

#ifdef G_OS_WIN32
#ifdef HAVE_GST_D3D12
  if (priv->api.active == GST_AMF_API_D3D12) {
    buffer = gst_amf_encoder_upload_buffer_d3d12 (self, frame->input_buffer);
  } else
#endif
  if (priv->api.active == GST_AMF_API_D3D11) {
    buffer = gst_amf_encoder_upload_buffer_d3d11 (self, frame->input_buffer);
  } else
#endif /* G_OS_WIN32 */
  {
    /* No pre-upload on Vulkan/host: the surface creator selects native
     * import / host import / host copy directly from the input buffer. */
    buffer = gst_buffer_ref (frame->input_buffer);
  }
  if (!buffer)
    goto error;

  frame_data = g_new0 (GstAmfEncoderFrameData, 1);
  frame_data->buffer = buffer;

#ifdef G_OS_WIN32
#ifdef HAVE_GST_D3D12
  if (priv->api.active == GST_AMF_API_D3D12) {
    gst_buffer_map (frame_data->buffer, &frame_data->info, GST_MAP_READ_D3D12);
  } else
#endif
  if (priv->api.active == GST_AMF_API_D3D11) {
    gst_buffer_map (frame_data->buffer, &frame_data->info,
        (GstMapFlags) (GST_MAP_READ | GST_MAP_D3D11));
  } else
#endif /* G_OS_WIN32 */
#ifdef HAVE_GST_VULKAN
  if (priv->api.active == GST_AMF_API_VULKAN) {
    /* Do not gst_buffer_map() the whole buffer on Vulkan: with multiple plane
     * memories, gst_buffer_map merges into a single system-memory block and
     * replaces VkImage memories, so peek_memory(0) is no longer
     * GstVulkanImageMemory. Vulkan path only needs the native VkImage from
     * the buffer. */
  } else
#endif
  {
    gst_buffer_map (frame_data->buffer, &frame_data->info, GST_MAP_READ);
  }
  gst_video_codec_frame_set_user_data (frame, frame_data,
      (GDestroyNotify) gst_amf_frame_data_free);

  result = gst_amf_encoder_create_surface_from_frame_data (self, frame_data,
      surface);
  if (result != AMF_OK) {
    GST_ERROR_OBJECT (self, "Failed to create surface, result %"
        GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
    goto error;
  }

  surface->SetCrop (0, 0, info->width, info->height);
  surface->SetPts (frame->pts / 100);
  if (GST_CLOCK_TIME_IS_VALID (frame->duration))
    surface->SetDuration (frame->duration / 100);

  result = surface->SetProperty (GST_AMF_BUFFER_PROP, user_data);
  if (result != AMF_OK) {
    GST_ERROR_OBJECT (self, "Failed to set user data on AMF surface");
    goto error;
  }

  klass->set_surface_prop (self, frame, surface.GetPtr ());
  gst_video_codec_frame_unref (frame);

  ret = gst_amf_encoder_submit_input (self, frame, surface.GetPtr ());
  if (ret == GST_FLOW_OK)
    ret = gst_amf_encoder_try_output (self, FALSE);
  if (ret == GST_AMF_ENCODER_FLOW_TRY_AGAIN)
    ret = GST_FLOW_OK;

  return ret;

error:
  /* Release the surface before finish_frame() frees frame_data, which may
   * still hold the host memory the surface aliases */
  surface = nullptr;
  gst_video_encoder_finish_frame (encoder, frame);

  return GST_FLOW_ERROR;
}

static GstFlowReturn
gst_amf_encoder_finish (GstVideoEncoder * encoder)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);

  GST_DEBUG_OBJECT (self, "Finish");

  gst_amf_encoder_drain (self, FALSE);

  return GST_FLOW_OK;
}

static gboolean
gst_amf_encoder_flush (GstVideoEncoder * encoder)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);

  GST_DEBUG_OBJECT (self, "Flush");

  gst_amf_encoder_drain (self, TRUE);

  return TRUE;
}

static gboolean
gst_amf_encoder_handle_context_query (GstAmfEncoder * self, GstQuery * query)
{
  GstAmfEncoderPrivate *priv = self->priv;
#ifdef G_OS_WIN32
  if (gst_amf_d3d_handle_context_query (GST_ELEMENT (self), query, &priv->d3d))
    return TRUE;
#endif
#ifdef HAVE_GST_VULKAN
  if (gst_amf_vk_handle_context_query (GST_ELEMENT (self), query,
          GST_PAD_SINK, &priv->vk))
    return TRUE;
#endif
  return FALSE;
}

static gboolean
gst_amf_encoder_sink_query (GstVideoEncoder * encoder, GstQuery * query)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);

  switch (GST_QUERY_TYPE (query)) {
    case GST_QUERY_CONTEXT:
      if (gst_amf_encoder_handle_context_query (self, query))
        return TRUE;
      break;
    default:
      break;
  }

  return GST_VIDEO_ENCODER_CLASS (parent_class)->sink_query (encoder, query);
}

static gboolean
gst_amf_encoder_src_query (GstVideoEncoder * encoder, GstQuery * query)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);

  switch (GST_QUERY_TYPE (query)) {
    case GST_QUERY_CONTEXT:
      if (gst_amf_encoder_handle_context_query (self, query))
        return TRUE;
      break;
    default:
      break;
  }

  return GST_VIDEO_ENCODER_CLASS (parent_class)->src_query (encoder, query);
}

static gboolean
gst_amf_encoder_propose_allocation (GstVideoEncoder * encoder, GstQuery * query)
{
  GstAmfEncoder *self = GST_AMF_ENCODER (encoder);
  GstAmfEncoderPrivate *priv = self->priv;
  GstVideoInfo info;
  GstBufferPool *pool;
  GstCaps *caps;
  guint size;
  GstStructure *config;
  GstCapsFeatures *features;
#ifdef G_OS_WIN32
  GstAmfEncoderClass *klass = GST_AMF_ENCODER_GET_CLASS (encoder);
  gboolean is_gpu_pool = FALSE;
  guint min_buffers = 0;
#endif

  gst_query_parse_allocation (query, &caps, nullptr);
  if (!caps) {
    GST_WARNING_OBJECT (self, "null caps in query");
    return FALSE;
  }

  if (!gst_video_info_from_caps (&info, caps)) {
    GST_WARNING_OBJECT (self, "Failed to convert caps into info");
    return FALSE;
  }

  features = gst_caps_get_features (caps, 0);

#ifdef HAVE_GST_VULKAN
  if (priv->api.active == GST_AMF_API_VULKAN) {
    gboolean upstream_vulkan = features && gst_caps_features_contains (features,
        GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE);

    if (upstream_vulkan && priv->vk.amf_device) {
      GST_INFO_OBJECT (self,
          "propose_allocation: upstream supports VulkanImage memory");
      pool = gst_amf_vk_new_pool (priv->vk.device, caps, &info);
      if (!pool) {
        GST_WARNING_OBJECT (self, "Failed to create Vulkan input pool");
        return FALSE;
      }
    } else {
      if (upstream_vulkan) {
        GST_INFO_OBJECT (self,
            "propose_allocation: upstream supports VulkanImage memory but the "
            "Vulkan zero-copy path is disabled (AMF runtime older than "
            GST_AMF_VERSION_FORMAT "); using system memory",
            GST_AMF_VERSION_ARGS (GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION));
      } else {
        GST_INFO_OBJECT (self,
            "propose_allocation: upstream does not support VulkanImage memory, "
            "using system memory");
      }
      pool = gst_video_buffer_pool_new ();

      config = gst_buffer_pool_get_config (pool);
      gst_buffer_pool_config_add_option (config,
          GST_BUFFER_POOL_OPTION_VIDEO_META);
      gst_buffer_pool_config_add_option (config,
          GST_BUFFER_POOL_OPTION_VIDEO_ALIGNMENT);
      gst_buffer_pool_config_set_params (config, caps,
          GST_VIDEO_INFO_SIZE (&info), 0, 0);

      if (!gst_buffer_pool_set_config (pool, config)) {
        GST_WARNING_OBJECT (self, "Failed to set pool config");
        gst_object_unref (pool);
        return FALSE;
      }
    }

    config = gst_buffer_pool_get_config (pool);
    gst_buffer_pool_config_get_params (config, nullptr, &size, nullptr,
        nullptr);
    gst_structure_free (config);

    gst_query_add_allocation_pool (query, pool, size, 0, 0);
    gst_query_add_allocation_meta (query, GST_VIDEO_META_API_TYPE, nullptr);
    gst_object_unref (pool);

    return TRUE;
  }
#endif /* HAVE_GST_VULKAN */

#ifdef G_OS_WIN32
#ifdef HAVE_GST_D3D12
  if (priv->api.active == GST_AMF_API_D3D12) {
    if (features && gst_caps_features_contains (features,
            GST_CAPS_FEATURE_MEMORY_D3D12_MEMORY)) {
      GST_DEBUG_OBJECT (self, "upstream support d3d12 memory");
      pool = gst_d3d12_buffer_pool_new (priv->d3d.d3d12_device);
      is_gpu_pool = TRUE;
    } else {
      pool = gst_video_buffer_pool_new ();
    }
  } else
#endif
  {
    if (features && gst_caps_features_contains (features,
            GST_CAPS_FEATURE_MEMORY_D3D11_MEMORY)) {
      GST_DEBUG_OBJECT (self, "upstream support d3d11 memory");
      pool = gst_d3d11_buffer_pool_new (priv->d3d.d3d11_device);
      is_gpu_pool = TRUE;
    } else {
      pool = gst_video_buffer_pool_new ();
    }
  }
  if (is_gpu_pool)
    min_buffers = klass->input_queue_size;

  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_add_option (config, GST_BUFFER_POOL_OPTION_VIDEO_META);
  if (!is_gpu_pool) {
    gst_buffer_pool_config_add_option (config,
        GST_BUFFER_POOL_OPTION_VIDEO_ALIGNMENT);
  }

  size = GST_VIDEO_INFO_SIZE (&info);
  gst_buffer_pool_config_set_params (config, caps, size, min_buffers, 0);

  if (is_gpu_pool) {
#ifdef HAVE_GST_D3D12
    if (priv->api.active == GST_AMF_API_D3D12) {
      GstD3D12AllocationParams *params12 =
          gst_d3d12_allocation_params_new (priv->d3d.d3d12_device, &info,
          GST_D3D12_ALLOCATION_FLAG_DEFAULT,
          D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS,
          D3D12_HEAP_FLAG_SHARED);
      gst_buffer_pool_config_set_d3d12_allocation_params (config, params12);
      gst_d3d12_allocation_params_free (params12);
    } else
#endif
    {
      GstD3D11AllocationParams *params =
          gst_d3d11_allocation_params_new (priv->d3d.d3d11_device, &info,
          GST_D3D11_ALLOCATION_FLAG_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0);
      gst_buffer_pool_config_set_d3d11_allocation_params (config, params);
      gst_d3d11_allocation_params_free (params);
    }
  }

  if (!gst_buffer_pool_set_config (pool, config)) {
    GST_WARNING_OBJECT (self, "Failed to set pool config");
    gst_object_unref (pool);
    return FALSE;
  }

  /* d3d11/d3d12 buffer pools will update actual CPU accessible buffer size
   * based on allocated staging texture per gst_buffer_pool_set_config()
   * call, need query again to get the size */
  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_get_params (config, nullptr, &size, nullptr, nullptr);
  gst_structure_free (config);

  gst_query_add_allocation_pool (query, pool, size, min_buffers, 0);
  gst_query_add_allocation_meta (query, GST_VIDEO_META_API_TYPE, nullptr);
  gst_object_unref (pool);

  return TRUE;
#else
  GST_WARNING_OBJECT (self, "No active backend for propose_allocation");
  return FALSE;
#endif /* G_OS_WIN32 */
}

/* *INDENT-OFF* */
void
gst_amf_encoder_set_subclass_data (GstAmfEncoder * encoder, gint64 adapter_luid,
    guint device_index, const wchar_t * codec_id)
{
  GstAmfEncoderPrivate *priv;

  g_return_if_fail (GST_IS_AMF_ENCODER (encoder));

  priv = encoder->priv;
#ifdef G_OS_WIN32
  priv->d3d.adapter_luid = adapter_luid;
#endif
#ifdef HAVE_GST_VULKAN
  priv->vk.device_index = device_index;
#endif
  priv->codec_id = codec_id;
}
/* *INDENT-ON* */

/* Concrete api in use -- never AUTO. Subclasses overriding getcaps need
 * this to reapply the same filtering via gst_amf_filter_caps_by_api(). */
GstAmfApi
gst_amf_encoder_get_api (GstAmfEncoder * encoder)
{
  g_return_val_if_fail (GST_IS_AMF_ENCODER (encoder),
      gst_amf_get_concrete_default_api ());

  return encoder->priv->api.active;
}

/* Raw configured api (from the GST_AMF_API env var, see
 * gst_amf_get_default_api()) -- may be AUTO, unlike get_api(). Subclasses
 * overriding getcaps need this to reapply the same AUTO-skip via
 * gst_amf_filter_caps_by_api(). */
GstAmfApi
gst_amf_encoder_get_configured_api (GstAmfEncoder * encoder)
{
  g_return_val_if_fail (GST_IS_AMF_ENCODER (encoder), GST_AMF_DEFAULT_API);

  return encoder->priv->api.configured;
}

AMF_RESULT
gst_amf_encoder_set_pre_analysis_options (GstAmfEncoder * self,
    AMFComponent * comp, const GstAmfEncoderPreAnalysis * pa,
    GstAmfEncoderPASupportedOptions * pa_supported)
{
  AMF_RESULT result;
  if (pa_supported->activity_type) {
    result = comp->SetProperty (AMF_PA_ACTIVITY_TYPE,
        (AMF_PA_ACTIVITY_TYPE_ENUM) pa->activity_type);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis activity type, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->scene_change_detection) {
    result = comp->SetProperty (AMF_PA_SCENE_CHANGE_DETECTION_ENABLE,
        (amf_bool) pa->scene_change_detection);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis scene change detection, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->scene_change_detection_sensitivity) {
    result = comp->SetProperty (AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY,
        (AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY_ENUM)
        pa->scene_change_detection_sensitivity);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis scene change detection sensitivity, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->static_scene_detection) {
    result = comp->SetProperty (AMF_PA_STATIC_SCENE_DETECTION_ENABLE,
        (amf_bool) pa->static_scene_detection);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis static scene detection, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->static_scene_detection_sensitivity) {
    result = comp->SetProperty (AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY,
        (AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY_ENUM)
        pa->static_scene_detection_sensitivity);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis static scene detection sensitivity, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->initial_qp) {
    result = comp->SetProperty (AMF_PA_INITIAL_QP_AFTER_SCENE_CHANGE,
        (amf_int64) pa->initial_qp);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self, "Failed to set pre-analysis initial QP, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->max_qp) {
    result = comp->SetProperty (AMF_PA_MAX_QP_BEFORE_FORCE_SKIP,
        (amf_int64) pa->max_qp);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self, "Failed to set pre-analysis max QP, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->caq_strength) {
    result = comp->SetProperty (AMF_PA_CAQ_STRENGTH,
        (amf_int64) pa->caq_strength);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis CAQ strength, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->frame_sad) {
    result = comp->SetProperty (AMF_PA_FRAME_SAD_ENABLE,
        (amf_bool) pa->frame_sad);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis frame SAD algorithm, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->ltr) {
    result = comp->SetProperty (AMF_PA_LTR_ENABLE, (amf_bool) pa->ltr);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis automatic Long Term Reference frame management, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->lookahead_buffer_depth) {
    result = comp->SetProperty (AMF_PA_LOOKAHEAD_BUFFER_DEPTH,
        (amf_int64) pa->lookahead_buffer_depth);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis lookahead buffer depth, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->paq_mode) {
    result = comp->SetProperty (AMF_PA_PAQ_MODE, (amf_int64) pa->paq_mode);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self, "Failed to set pre-analysis PAQ mode, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->taq_mode) {
    result = comp->SetProperty (AMF_PA_TAQ_MODE, (amf_int64) pa->taq_mode);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self, "Failed to set pre-analysis TAQ mode, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  if (pa_supported->hmqb_mode) {
    result = comp->SetProperty (AMF_PA_HIGH_MOTION_QUALITY_BOOST_MODE,
        (amf_int64) pa->hmqb_mode);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (self,
          "Failed to set pre-analysis high motion quality boost mode, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return result;
    }
  }
  return AMF_OK;
}

void
gst_amf_encoder_check_pa_supported_options (GstAmfEncoderPASupportedOptions *
    pa_supported, AMFComponent * comp)
{
  if (comp->HasProperty (AMF_PA_ACTIVITY_TYPE))
    pa_supported->activity_type = TRUE;
  if (comp->HasProperty (AMF_PA_SCENE_CHANGE_DETECTION_ENABLE))
    pa_supported->scene_change_detection = TRUE;
  if (comp->HasProperty (AMF_PA_SCENE_CHANGE_DETECTION_SENSITIVITY))
    pa_supported->scene_change_detection_sensitivity = TRUE;
  if (comp->HasProperty (AMF_PA_STATIC_SCENE_DETECTION_ENABLE))
    pa_supported->static_scene_detection = TRUE;
  if (comp->HasProperty (AMF_PA_STATIC_SCENE_DETECTION_SENSITIVITY))
    pa_supported->static_scene_detection_sensitivity = TRUE;
  if (comp->HasProperty (AMF_PA_INITIAL_QP_AFTER_SCENE_CHANGE))
    pa_supported->initial_qp = TRUE;
  if (comp->HasProperty (AMF_PA_MAX_QP_BEFORE_FORCE_SKIP))
    pa_supported->max_qp = TRUE;
  if (comp->HasProperty (AMF_PA_CAQ_STRENGTH))
    pa_supported->caq_strength = TRUE;
  if (comp->HasProperty (AMF_PA_FRAME_SAD_ENABLE))
    pa_supported->frame_sad = TRUE;
  if (comp->HasProperty (AMF_PA_LTR_ENABLE))
    pa_supported->ltr = TRUE;
  if (comp->HasProperty (AMF_PA_LOOKAHEAD_BUFFER_DEPTH))
    pa_supported->lookahead_buffer_depth = TRUE;
  if (comp->HasProperty (AMF_PA_PAQ_MODE))
    pa_supported->paq_mode = TRUE;
  if (comp->HasProperty (AMF_PA_TAQ_MODE))
    pa_supported->taq_mode = TRUE;
  if (comp->HasProperty (AMF_PA_HIGH_MOTION_QUALITY_BOOST_MODE))
    pa_supported->hmqb_mode = TRUE;
}

static gboolean
gst_amf_encoder_set_color_property (GstAmfEncoder * encoder,
    amf::AMFComponent * comp, const wchar_t *name, amf_int64 value,
    const gchar * desc)
{
  AMF_RESULT result;

  if (!comp->HasProperty (name)) {
    GST_WARNING_OBJECT (encoder,
        "%s is not supported by AMF runtime. Skipping", desc);
    return TRUE;
  }

  result = comp->SetProperty (name, value);
  if (result != AMF_OK) {
    GST_ERROR_OBJECT (encoder, "Failed to set %s, result %"
        GST_AMF_RESULT_FORMAT, desc, GST_AMF_RESULT_ARGS (result));
    return FALSE;
  }

  return TRUE;
}

gboolean
gst_amf_encoder_set_color_info (GstAmfEncoder * encoder,
    amf::AMFComponent * comp, GstVideoCodecState * state,
    const GstAmfColorInfoPropertyNames * names,
    gboolean avoid_bt601_color_profile)
{
  GstVideoInfo *info = &state->info;
  const GstVideoColorimetry *cinfo = &info->colorimetry;
  amf_int64 color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_UNKNOWN;

  switch (cinfo->matrix) {
    case GST_VIDEO_COLOR_MATRIX_BT601:
      if (avoid_bt601_color_profile)
        break;

      if (cinfo->range == GST_VIDEO_COLOR_RANGE_0_255) {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_FULL_601;
      } else {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_601;
      }
      break;

    case GST_VIDEO_COLOR_MATRIX_BT709:
      if (cinfo->range == GST_VIDEO_COLOR_RANGE_0_255) {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_FULL_709;
      } else {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_709;
      }
      break;
    case GST_VIDEO_COLOR_MATRIX_BT2020:
      if (cinfo->range == GST_VIDEO_COLOR_RANGE_0_255) {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_FULL_2020;
      } else {
        color_profile = AMF_VIDEO_CONVERTER_COLOR_PROFILE_2020;
      }
      break;
    default:
      break;
  }

  if (!gst_amf_encoder_set_color_property (encoder, comp,
          names->output_color_profile, color_profile, "output color profile"))
    return FALSE;

  if (!gst_amf_encoder_set_color_property (encoder, comp,
          names->output_transfer_characteristic,
          (amf_int64) gst_video_transfer_function_to_iso (cinfo->transfer),
          "output transfer characteristic"))
    return FALSE;

  if (!gst_amf_encoder_set_color_property (encoder, comp,
          names->output_color_primaries,
          (amf_int64) gst_video_color_primaries_to_iso (cinfo->primaries),
          "output color primaries"))
    return FALSE;

  if (!gst_amf_encoder_set_color_property (encoder, comp,
          names->output_matrix_coeff,
          (amf_int64) gst_video_color_matrix_to_iso (cinfo->matrix),
          "output matrix coefficients"))
    return FALSE;

  if (cinfo->transfer == GST_VIDEO_TRANSFER_SMPTE2084 &&
      state->mastering_display_info && state->content_light_level) {
    if (!comp->HasProperty (names->input_hdr_metadata)) {
      GST_WARNING_OBJECT (encoder,
          "HDR metadata is not supported by AMF runtime. Skipping");
      return TRUE;
    }

    AMFBuffer *hdrmeta_buffer = NULL;
    AMF_RESULT result = comp->GetContext ()->AllocBuffer (AMF_MEMORY_HOST,
        sizeof (AMFHDRMetadata), &hdrmeta_buffer);
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (encoder,
          "Failed to allocate HDR metadata buffer, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return FALSE;
    }
    AMFHDRMetadata *hdrmeta = (AMFHDRMetadata *) hdrmeta_buffer->GetNative ();
    GstVideoMasteringDisplayInfo *minfo = state->mastering_display_info;
    GstVideoContentLightLevel *cllinfo = state->content_light_level;
    hdrmeta->maxMasteringLuminance =
        (amf_uint32) minfo->max_display_mastering_luminance;
    hdrmeta->minMasteringLuminance =
        (amf_uint32) minfo->min_display_mastering_luminance;

    hdrmeta->redPrimary[0] = minfo->display_primaries[0].x;
    hdrmeta->redPrimary[1] = minfo->display_primaries[0].y;

    hdrmeta->greenPrimary[0] = minfo->display_primaries[1].x;
    hdrmeta->greenPrimary[1] = minfo->display_primaries[1].y;

    hdrmeta->bluePrimary[0] = minfo->display_primaries[2].x;
    hdrmeta->bluePrimary[1] = minfo->display_primaries[2].y;

    hdrmeta->whitePoint[0] = minfo->white_point.x;
    hdrmeta->whitePoint[1] = minfo->white_point.y;

    hdrmeta->maxContentLightLevel =
        (amf_uint16) cllinfo->max_content_light_level;
    hdrmeta->maxFrameAverageLightLevel =
        (amf_uint16) cllinfo->max_frame_average_light_level;

    result = comp->SetProperty (names->input_hdr_metadata, hdrmeta_buffer);
    hdrmeta_buffer->Release ();
    if (result != AMF_OK) {
      GST_ERROR_OBJECT (encoder, "Failed to set HDR metadata, result %"
          GST_AMF_RESULT_FORMAT, GST_AMF_RESULT_ARGS (result));
      return FALSE;
    }
  }
  return TRUE;
}

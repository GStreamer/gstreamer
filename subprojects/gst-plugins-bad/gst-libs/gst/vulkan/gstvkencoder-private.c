/*
 * GStreamer
 * Copyright (C) 2024 Igalia, S.L.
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

#include "gstvkencoder-private.h"

#include "gstvkphysicaldevice-private.h"
#include "gstvkvideo-private.h"

typedef struct _GstVulkanEncoderPrivate GstVulkanEncoderPrivate;

struct _GstVulkanEncoderPrivate
{
  GstVulkanHandle *session_params;

  GstCaps *profile_caps;

  GstVulkanEncoderCallbacks callbacks;
  gpointer callbacks_user_data;
  GDestroyNotify callbacks_notify;

  GstVulkanOperation *exec;

  GstVulkanVideoSession session;
  GstVulkanVideoCapabilities caps;
  VkVideoFormatPropertiesKHR format;

  GstVulkanVideoProfile profile;

  gboolean vk_loaded;
  GstVulkanVideoFunctions vk;

  GstVulkanEncoderPicture *slots[32];

  guint32 quality;
  VkVideoEncodeRateControlModeFlagBitsKHR rc_mode;

  gboolean started;
  gboolean session_reset;

  /* Rate control state currently configured in the video session. It is
   * sent to the driver either through the reset control command or through a
   * rate-control-only control command. */
  gboolean rc_update;
  VkVideoEncodeRateControlInfoKHR active_rc_info;
  VkVideoEncodeRateControlLayerInfoKHR active_rc_layer;
  union
  {
    VkVideoEncodeH264RateControlLayerInfoKHR h264;
    VkVideoEncodeH265RateControlLayerInfoKHR h265;
    VkVideoEncodeAV1RateControlLayerInfoKHR av1;
  } active_codec_rc_layer;
  union
  {
    VkVideoEncodeH264RateControlInfoKHR h264;
    VkVideoEncodeH265RateControlInfoKHR h265;
    VkVideoEncodeAV1RateControlInfoKHR av1;
  } active_codec_rc_info;

  gboolean layered_dpb;
  GstBufferPool *dpb_pool;
  GstBuffer *layered_buffer;
  GstVulkanImageView *layered_view;

  GstBufferPool *bitstream_pool;
  gsize bitstream_size;
};

/**
 * SECTION:vkencoder
 * @title: GstVulkanEncoder
 * @short_description: Generic Vulkan Video Encoder
 */

#define GST_CAT_DEFAULT gst_vulkan_encoder_debug
GST_DEBUG_CATEGORY (GST_CAT_DEFAULT);

#define gst_vulkan_encoder_parent_class parent_class
G_DEFINE_TYPE_WITH_CODE (GstVulkanEncoder, gst_vulkan_encoder,
    GST_TYPE_OBJECT, G_ADD_PRIVATE (GstVulkanEncoder));

const uint32_t _vk_codec_supported_extensions[] = {
  [GST_VK_VIDEO_EXTENSION_ENCODE_H264] = VK_MAKE_VIDEO_STD_VERSION (0, 9, 11),
  [GST_VK_VIDEO_EXTENSION_ENCODE_H265] = VK_MAKE_VIDEO_STD_VERSION (0, 9, 12),
  [GST_VK_VIDEO_EXTENSION_ENCODE_AV1] = VK_MAKE_VIDEO_STD_VERSION (0, 9, 1),
};

static gboolean
_populate_function_table (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);

  if (priv->vk_loaded)
    return TRUE;

  priv->vk_loaded =
      gst_vulkan_video_get_vk_functions (self->queue->device, &priv->vk,
      self->codec);
  return priv->vk_loaded;
}

static void
_clear_dpb_pool (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);

  GST_DEBUG_OBJECT (self, "Destroying DBP pool and related buffers");
  if (priv->layered_view)
    gst_vulkan_image_view_unref (priv->layered_view);
  gst_clear_buffer (&priv->layered_buffer);
  gst_clear_object (&priv->dpb_pool);
}

static void
_clear_bitstream_pool (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);

  if (priv->bitstream_pool) {
    gst_buffer_pool_set_active (priv->bitstream_pool, FALSE);
    gst_clear_object (&priv->bitstream_pool);
  }
  priv->bitstream_size = 0;
}

static gboolean
_bitstream_pool_ensure (GstVulkanEncoder * self, gsize size)
{
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);
  GstCaps *profile_caps;
  GstStructure *config;
  GstBufferPool *pool;
  guint pool_size = 0;

  if (priv->bitstream_pool && size <= priv->bitstream_size)
    return TRUE;

  _clear_bitstream_pool (self);

  profile_caps = gst_vulkan_encoder_profile_caps (self);
  if (!profile_caps)
    return FALSE;

  pool = gst_vulkan_buffer_pool_new (self->queue->device);
  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_set_params (config, profile_caps, size, 0, 0);
  gst_vulkan_buffer_pool_config_set_allocation_params (config,
      VK_BUFFER_USAGE_VIDEO_ENCODE_DST_BIT_KHR,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  gst_caps_unref (profile_caps);

  if (!gst_buffer_pool_set_config (pool, config)) {
    GST_ERROR_OBJECT (self, "Failed to configure the bitstream pool");
    gst_object_unref (pool);
    return FALSE;
  }

  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_get_params (config, NULL, &pool_size, NULL, NULL);
  gst_structure_free (config);

  if (!gst_buffer_pool_set_active (pool, TRUE)) {
    GST_ERROR_OBJECT (self, "Failed to activate the bitstream pool");
    gst_object_unref (pool);
    return FALSE;
  }

  priv->bitstream_pool = pool;
  priv->bitstream_size = pool_size;

  return TRUE;
}

static void
gst_vulkan_encoder_finalize (GObject * object)
{
  GstVulkanEncoder *self = GST_VULKAN_ENCODER (object);
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);

  _clear_dpb_pool (self);
  _clear_bitstream_pool (self);

  if (priv->callbacks_user_data && priv->callbacks_notify) {
    priv->callbacks_notify (priv->callbacks_user_data);
    priv->callbacks_user_data = NULL;
    priv->callbacks_notify = NULL;
  }

  gst_clear_object (&self->queue);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_vulkan_encoder_init (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  priv = gst_vulkan_encoder_get_instance_private (self);

  priv->rc_mode = VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DISABLED_BIT_KHR;
}

static void
gst_vulkan_encoder_class_init (GstVulkanEncoderClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);

  gobject_class->finalize = gst_vulkan_encoder_finalize;
}

static void
gst_vulkan_handle_free_video_session_parameters (GstVulkanHandle * handle,
    gpointer data)
{
  PFN_vkDestroyVideoSessionParametersKHR vkDestroyVideoSessionParameters;

  g_return_if_fail (handle != NULL);
  g_return_if_fail (handle->handle != VK_NULL_HANDLE);
  g_return_if_fail (handle->type ==
      GST_VULKAN_HANDLE_TYPE_VIDEO_SESSION_PARAMETERS);
  g_return_if_fail (handle->user_data);

  vkDestroyVideoSessionParameters = handle->user_data;
  vkDestroyVideoSessionParameters (handle->device->device,
      (VkVideoSessionKHR) handle->handle, NULL);
}

static GstVulkanHandle *
gst_vulkan_encoder_new_video_session_parameters (GstVulkanEncoder * self,
    GstVulkanEncoderParameters * params, GError ** error)
{
  GstVulkanEncoderPrivate *priv;
  VkVideoSessionParametersCreateInfoKHR session_params_info;
  VkVideoEncodeQualityLevelInfoKHR quality_info;
  VkResult res;
  VkVideoSessionParametersKHR session_params;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), NULL);
  g_return_val_if_fail (params != NULL, NULL);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (!priv->session.session)
    return NULL;

  /* *INDENT-OFF* */
  quality_info = (VkVideoEncodeQualityLevelInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_QUALITY_LEVEL_INFO_KHR,
    .pNext = params,
    .qualityLevel = priv->quality,
  };
  session_params_info = (VkVideoSessionParametersCreateInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_PARAMETERS_CREATE_INFO_KHR,
    .pNext = &quality_info,
    .videoSession = priv->session.session->handle,
  };
  /* *INDENT-ON* */

  res = priv->vk.CreateVideoSessionParameters (self->queue->device->device,
      &session_params_info, NULL, &session_params);
  if (gst_vulkan_error_to_g_error (res, error,
          "vkCreateVideoSessionParametersKHR") != VK_SUCCESS)
    return NULL;

  return gst_vulkan_handle_new_wrapped (self->queue->device,
      GST_VULKAN_HANDLE_TYPE_VIDEO_SESSION_PARAMETERS,
      (GstVulkanHandleTypedef) session_params,
      gst_vulkan_handle_free_video_session_parameters,
      priv->vk.DestroyVideoSessionParameters);
}

/**
 * gst_vulkan_encode_picture_init:
 * @pic: the #GstVulkanEncoderPicture to initialize
 * @self: the #GstVulkanEncoder with the pool's configuration.
 * @in_buffer: (transfer none): the input #GstBuffer.
 * @size: size of the output buffer
 *
 * Initialize @pic structure.
 *
 * Returns: %TRUE if @pic was initialized correctly; otherwise %FALSE
 */
gboolean
gst_vulkan_encoder_picture_init (GstVulkanEncoderPicture * pic,
    GstVulkanEncoder * self, GstBuffer * in_buffer, gsize size)
{
  GstVulkanEncoderPrivate *priv;
  gsize size_aligned;

  g_return_val_if_fail (pic != NULL, FALSE);
  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);
  g_return_val_if_fail (GST_IS_BUFFER (in_buffer), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  size_aligned = GST_ROUND_UP_N (size,
      priv->caps.caps.minBitstreamBufferSizeAlignment);

  /* No slot attributed yet; -1 avoids releasing a live slot in clear(). */
  pic->dpb_slot.slotIndex = -1;
  pic->dpb_buffer = NULL;
  pic->in_buffer = NULL;
  pic->out_buffer = NULL;
  pic->img_view = NULL;
  pic->dpb_view = NULL;

  if (priv->layered_dpb) {
    g_assert (priv->layered_buffer);
    pic->dpb_buffer = gst_buffer_ref (priv->layered_buffer);
  } else {
    GstFlowReturn ret;

    g_assert (GST_IS_BUFFER_POOL (priv->dpb_pool));
    ret =
        gst_buffer_pool_acquire_buffer (priv->dpb_pool, &pic->dpb_buffer, NULL);
    if (ret != GST_FLOW_OK)
      return FALSE;
  }
  pic->in_buffer = gst_buffer_ref (in_buffer);
  if (!_bitstream_pool_ensure (self, size_aligned) ||
      gst_buffer_pool_acquire_buffer (priv->bitstream_pool, &pic->out_buffer,
          NULL) != GST_FLOW_OK) {
    gst_clear_buffer (&pic->in_buffer);
    gst_clear_buffer (&pic->dpb_buffer);
    return FALSE;
  }
  pic->bitstream_header_size = 0;

  pic->img_view = gst_vulkan_video_image_create_view (pic->in_buffer,
      priv->layered_dpb, TRUE, NULL);
  if (!pic->img_view) {
    GST_WARNING_OBJECT (self, "Couldn't create an encode view of the input");
    gst_clear_buffer (&pic->in_buffer);
    gst_clear_buffer (&pic->dpb_buffer);
    gst_clear_buffer (&pic->out_buffer);
    return FALSE;
  }

  if (priv->layered_dpb) {
    pic->dpb_view = gst_vulkan_image_view_ref (priv->layered_view);
  } else {
    pic->dpb_view = gst_vulkan_video_image_create_view (pic->dpb_buffer,
        priv->layered_dpb, FALSE, NULL);
  }

  return TRUE;
}

/**
 * gst_vulkan_encoder_picture_clear:
 * @pic: the #GstVulkanEncoderPicture to free.
 * @self: the #GstVulkanEncoder instance.
 *
 * Release data of @pic.
 */
void
gst_vulkan_encoder_picture_clear (GstVulkanEncoderPicture * pic,
    GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_ENCODER (self));
  g_return_if_fail (pic != NULL);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (pic->dpb_slot.slotIndex >= 0) {
    priv->slots[pic->dpb_slot.slotIndex] = NULL;
    pic->dpb_slot.slotIndex = -1;
  }

  gst_clear_buffer (&pic->in_buffer);
  gst_clear_buffer (&pic->dpb_buffer);
  gst_clear_buffer (&pic->out_buffer);

  gst_vulkan_image_view_unref (pic->img_view);
  pic->img_view = NULL;

  gst_vulkan_image_view_unref (pic->dpb_view);
  pic->dpb_view = NULL;
}

/**
 * gst_vulkan_encoder_is_started:
 * @self: a #GstVulkanEncoder
 *
 * Returns: whether gst_vulkan_encoder_start() was called correctly previously.
 */
gboolean
gst_vulkan_encoder_is_started (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);
  return priv->started;
}


/**
 * gst_vulkan_encoder_caps:
 * @self: a #GstVulkanEncoder
 * @caps: (out): a #GstVulkanVideoCapabilities
 *
 * Get the #GstVulkanVideoCapabilities of the encoder if available
 *
 * Returns: whether the encoder has vulkan encoder caps.
 *
 */
gboolean
gst_vulkan_encoder_caps (GstVulkanEncoder * self,
    GstVulkanVideoCapabilities * caps)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (!priv->started)
    return FALSE;

  if (caps) {
    *caps = priv->caps;
    caps->caps.pNext = &caps->encoder.caps;
    caps->encoder.caps.pNext = &caps->encoder.codec;
  }

  return TRUE;
}

/**
 * gst_vulkan_encoder_profile_caps:
 * @self: a #GstVulkanEncoder
 *
 * Get the #GstCaps according to the encoder video profile
 *
 * Returns: (transfer full): #GstCaps of the profile defined at gst_vulkan_encoder_start()
 *
 */
GstCaps *
gst_vulkan_encoder_profile_caps (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), NULL);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (!priv->started)
    return NULL;

  return gst_caps_ref (priv->profile_caps);
}

/**
 * gst_vulkan_encoder_quality_level:
 * @self: a #GstVulkanEncoder
 *
 * Get the current encoding quality level.
 *
 * Returns: the quality level
 */
guint32
gst_vulkan_encoder_quality_level (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), 0);

  priv = gst_vulkan_encoder_get_instance_private (self);

  return priv->quality;
}

/**
 * gst_vulkan_encoder_rc_mdoe:
 * @self: a #GstVulkanEncoder
 *
 * Get the current rate control mode.
 *
 * Returns: the rate control mode
 */
guint32
gst_vulkan_encoder_rc_mode (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self),
      VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DEFAULT_KHR);

  priv = gst_vulkan_encoder_get_instance_private (self);

  return priv->rc_mode;
}

/**
 * gst_vulkan_encoder_stop:
 * @self: a #GstVulkanEncoder
 *
 * Stop the encoder.
 *
 * Returns: whether the encoder stopped correctly.
 *
 */
gboolean
gst_vulkan_encoder_stop (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  _clear_bitstream_pool (self);

  if (!priv->started)
    return TRUE;

  gst_vulkan_video_session_destroy (&priv->session);

  gst_clear_caps (&priv->profile_caps);

  gst_clear_vulkan_handle (&priv->session_params);

  gst_clear_object (&priv->exec);

  priv->started = FALSE;
  priv->rc_update = FALSE;

  return TRUE;
}

/**
 * gst_vulkan_encoder_request_rate_control_update:
 * @self: a #GstVulkanEncoder
 *
 * Requests the current rate control configuration to be sent to the driver
 * with a rate-control-only vkCmdControlVideoCodingKHR() on the next frame.
 *
 * This does not reset the video session, so it does not invalidate the DPB
 * or force an IDR.
 */
void
gst_vulkan_encoder_request_rate_control_update (GstVulkanEncoder * self)
{
  GstVulkanEncoderPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_ENCODER (self));

  priv = gst_vulkan_encoder_get_instance_private (self);

  priv->rc_update = TRUE;
}

static void
_store_active_rc_state (GstVulkanEncoderPrivate * priv, guint codec,
    const VkVideoEncodeRateControlInfoKHR * rc_info,
    const VkVideoEncodeRateControlLayerInfoKHR * rc_layer)
{
  priv->active_rc_info = *rc_info;
  priv->active_rc_layer = *rc_layer;

  priv->active_rc_info.pNext = NULL;
  priv->active_rc_layer.pNext = NULL;

  switch (codec) {
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H264_BIT_KHR:
      if (rc_info->pNext) {
        priv->active_codec_rc_info.h264 =
            *(const VkVideoEncodeH264RateControlInfoKHR *) rc_info->pNext;
        priv->active_codec_rc_info.h264.pNext = NULL;
        priv->active_rc_info.pNext = &priv->active_codec_rc_info.h264;
      }
      if (rc_layer->pNext) {
        priv->active_codec_rc_layer.h264 =
            *(const VkVideoEncodeH264RateControlLayerInfoKHR *)
            rc_layer->pNext;
        priv->active_rc_layer.pNext = &priv->active_codec_rc_layer.h264;
      }
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H265_BIT_KHR:
      if (rc_info->pNext) {
        priv->active_codec_rc_info.h265 =
            *(const VkVideoEncodeH265RateControlInfoKHR *) rc_info->pNext;
        priv->active_codec_rc_info.h265.pNext = NULL;
        priv->active_rc_info.pNext = &priv->active_codec_rc_info.h265;
      }
      if (rc_layer->pNext) {
        priv->active_codec_rc_layer.h265 =
            *(const VkVideoEncodeH265RateControlLayerInfoKHR *)
            rc_layer->pNext;
        priv->active_rc_layer.pNext = &priv->active_codec_rc_layer.h265;
      }
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_AV1_BIT_KHR:
      if (rc_info->pNext) {
        priv->active_codec_rc_info.av1 =
            *(const VkVideoEncodeAV1RateControlInfoKHR *) rc_info->pNext;
        priv->active_codec_rc_info.av1.pNext = NULL;
        priv->active_rc_info.pNext = &priv->active_codec_rc_info.av1;
      }
      if (rc_layer->pNext) {
        priv->active_codec_rc_layer.av1 =
            *(const VkVideoEncodeAV1RateControlLayerInfoKHR *)
            rc_layer->pNext;
        priv->active_rc_layer.pNext = &priv->active_codec_rc_layer.av1;
      }
      break;
    default:
      break;
  }

  priv->active_rc_info.pLayers =
      priv->active_rc_info.layerCount ? &priv->active_rc_layer : NULL;
}

#ifndef GST_DISABLE_GST_DEBUG
static const char *
_rate_control_mode_to_str (VkVideoEncodeRateControlModeFlagBitsKHR rc_mode)
{
  const struct
  {
    VkVideoEncodeRateControlModeFlagBitsKHR mode;
    const char *str;
  } _RateControlMap[] = {
    {VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DEFAULT_KHR, "DEFAULT"},
#define F(mode) { G_PASTE(G_PASTE(VK_VIDEO_ENCODE_RATE_CONTROL_MODE_, mode), _BIT_KHR), G_STRINGIFY(mode) }
    F (DISABLED),
    F (CBR),
    F (VBR),
#undef F
  };

  for (int i = 0; i <= G_N_ELEMENTS (_RateControlMap); i++) {
    if (rc_mode == _RateControlMap[i].mode)
      return _RateControlMap[i].str;
  }
  return "UNKNOWN";
}
#endif

static void
_rate_control_mode_validate (GstVulkanEncoder * self,
    const GstVulkanVideoCapabilities * vk_caps,
    VkVideoEncodeRateControlModeFlagBitsKHR * rc_mode)
{
  const VkVideoEncodeRateControlModeFlagBitsKHR rc_modes[] = {
    VK_VIDEO_ENCODE_RATE_CONTROL_MODE_CBR_BIT_KHR,
    VK_VIDEO_ENCODE_RATE_CONTROL_MODE_VBR_BIT_KHR,
    VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DISABLED_BIT_KHR,
  };

  if (*rc_mode == VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DEFAULT_KHR)
    return;

  if (!(vk_caps->encoder.caps.rateControlModes & *rc_mode)) {
    *rc_mode = VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DEFAULT_KHR;
    for (int i = 0; i < G_N_ELEMENTS (rc_modes); i++) {
      if ((vk_caps->encoder.caps.rateControlModes) & rc_modes[i]) {
        *rc_mode = rc_modes[i];
        break;
      }
    }
  }

  GST_DEBUG_OBJECT (self, "rate control mode is forced to: %s",
      _rate_control_mode_to_str (*rc_mode));
}

/**
 * gst_vulkan_encoder_start:
 * @self: a #GstVulkanEncoder
 * @profile: a #GstVulkanVideoProfile
 * @session_create_pnext: a VkInStructure for video session chaining
 * @codec_quality_props: codec specific quality structure to fetch
 * @error: (out) : an error result in case of failure or %NULL
 *
 * Start the encoding session according to a valid Vulkan profile
 *
 * Returns: whether the encoder started correctly.
 *
 */
gboolean
gst_vulkan_encoder_start (GstVulkanEncoder * self,
    GstVulkanVideoProfile * profile, gconstpointer session_create_pnext,
    GError ** error)
{
  GstVulkanEncoderPrivate *priv;
  VkVideoSessionCreateInfoKHR session_create;
  VkFormat vk_format = VK_FORMAT_UNDEFINED;
  guint i, codec_idx;
  GstVulkanCommandPool *cmd_pool;
  GstVulkanPhysicalDevice *phy_dev;
  VkQueryPoolVideoEncodeFeedbackCreateInfoKHR query_create;
  GArray *fmts;
  GstVideoFormat format;
  GError *query_err = NULL;
  const VkVideoEncodeFeedbackFlagsKHR feedback_flags =
      VK_VIDEO_ENCODE_FEEDBACK_BITSTREAM_BUFFER_OFFSET_BIT_KHR |
      VK_VIDEO_ENCODE_FEEDBACK_BITSTREAM_BYTES_WRITTEN_BIT_KHR;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);
  g_return_val_if_fail (profile != NULL, FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (priv->started)
    return TRUE;

  if (!_populate_function_table (self)) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "Couldn't load Vulkan Video functions");
    return FALSE;
  }

  switch (self->codec) {
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H264_BIT_KHR:
      codec_idx = GST_VK_VIDEO_EXTENSION_ENCODE_H264;
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H265_BIT_KHR:
      codec_idx = GST_VK_VIDEO_EXTENSION_ENCODE_H265;
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_AV1_BIT_KHR:
      codec_idx = GST_VK_VIDEO_EXTENSION_ENCODE_AV1;
      break;
    default:
      g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
          "Invalid codec");
      return FALSE;
  }

  if (!gst_vulkan_video_profile_is_valid (profile, self->codec)) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "Invalid profile");
    return FALSE;
  }

  if (_vk_codec_extensions[codec_idx].specVersion <
      _vk_codec_supported_extensions[codec_idx]) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "STD version headers [%i.%i.%i] not supported, need at least [%i.%i.%i],"
        " check your SDK path.",
        VK_CODEC_VERSION (_vk_codec_extensions[codec_idx].specVersion),
        VK_CODEC_VERSION (_vk_codec_supported_extensions[codec_idx]));
    return FALSE;
  }

  priv->profile = *profile;

  /* ensure the chain up of structure */
  priv->profile.usage.encode.pNext = &priv->profile.codec;
  priv->profile.profile.pNext = &priv->profile.usage.encode;

  phy_dev = self->queue->device->physical_device;
  if (!gst_vulkan_video_try_configuration (phy_dev, &priv->profile, &priv->caps,
          &priv->profile_caps, &fmts, error))
    return FALSE;

  if (_vk_codec_extensions[codec_idx].specVersion <
      priv->caps.caps.stdHeaderVersion.specVersion) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "The driver needs a newer version [%i.%i.%i] of the current headers"
        "%d.%d.%d, please update the code to support this driver.",
        VK_CODEC_VERSION (priv->caps.caps.stdHeaderVersion.specVersion),
        VK_CODEC_VERSION (_vk_codec_extensions[codec_idx].specVersion));
    goto failed;
  }

  if ((priv->caps.encoder.caps.supportedEncodeFeedbackFlags & feedback_flags) !=
      feedback_flags) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_FEATURE_NOT_PRESENT,
        "Driver does not support required encode feedback flags "
        "(BUFFER_OFFSET and BYTES_WRITTEN)");
    goto failed;
  }

  /* Get output format */
  for (i = 0; i < fmts->len; i++) {
    VkVideoFormatPropertiesKHR *fmt =
        &g_array_index (fmts, VkVideoFormatPropertiesKHR, i);

    format = gst_vulkan_format_to_video_format (fmt->format);
    if (format == GST_VIDEO_FORMAT_UNKNOWN) {
      GST_WARNING_OBJECT (self, "Unknown Vulkan format %i", fmt->format);
      continue;
    } else {
      vk_format = fmt->format;
      priv->format = *fmt;
      priv->format.pNext = NULL;
      break;
    }
  }
  g_array_unref (fmts);

  if (vk_format == VK_FORMAT_UNDEFINED) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "No valid input format found");
    goto failed;
  }

  cmd_pool = gst_vulkan_queue_create_command_pool (self->queue, error);
  if (!cmd_pool)
    goto failed;
  priv->exec = gst_vulkan_operation_new (cmd_pool);
  gst_object_unref (cmd_pool);

  /* *INDENT-OFF* */
  query_create = (VkQueryPoolVideoEncodeFeedbackCreateInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_QUERY_POOL_VIDEO_ENCODE_FEEDBACK_CREATE_INFO_KHR,
    .pNext = &profile->profile,
    .encodeFeedbackFlags = feedback_flags,
  };
  /* *INDENT-ON* */

  if (!gst_vulkan_operation_enable_query (priv->exec,
          VK_QUERY_TYPE_VIDEO_ENCODE_FEEDBACK_KHR, 1, &query_create,
          &query_err)) {
    if (query_err->code != VK_ERROR_FEATURE_NOT_PRESENT) {
      g_propagate_error (error, query_err);
      goto failed;
    }
    g_clear_error (&query_err);
  }

  GST_LOG_OBJECT (self, "Encoder capabilities for %" GST_PTR_FORMAT ":\n"
      "    Codec header version: %i.%i.%i (driver), %i.%i.%i (compiled)\n"
      "    Width from %i to %i\n"
      "    Height from %i to %i\n"
      "    Width granularity: %i\n"
      "    Height granularity: %i\n"
      "    Bitstream offset alignment: %" G_GUINT64_FORMAT "\n"
      "    Bitstream size alignment: %" G_GUINT64_FORMAT "\n"
      "    Maximum reference slots: %u\n"
      "    Maximum active references: %u\n"
      "    encode maximum bitrate: %" G_GUINT64_FORMAT "\n"
      "    encode quality levels: %i\n"
      "    encode image width granularity: %i\n"
      "    encode image height granularity: %i\n"
      "    encode pool feedback bitstream:%s%s%s%s\n"
      "    encode rate-control modes:%s%s\n"
      "    Capability flags:%s%s%s\n",
      priv->profile_caps,
      VK_CODEC_VERSION (priv->caps.caps.stdHeaderVersion.specVersion),
      VK_CODEC_VERSION (_vk_codec_extensions[codec_idx].specVersion),
      priv->caps.caps.minCodedExtent.width,
      priv->caps.caps.maxCodedExtent.width,
      priv->caps.caps.minCodedExtent.height,
      priv->caps.caps.maxCodedExtent.height,
      priv->caps.caps.pictureAccessGranularity.width,
      priv->caps.caps.pictureAccessGranularity.height,
      priv->caps.caps.minBitstreamBufferOffsetAlignment,
      priv->caps.caps.minBitstreamBufferSizeAlignment,
      priv->caps.caps.maxDpbSlots,
      priv->caps.caps.maxActiveReferencePictures,
      priv->caps.encoder.caps.maxBitrate,
      priv->caps.encoder.caps.maxQualityLevels,
      priv->caps.encoder.caps.encodeInputPictureGranularity.width,
      priv->caps.encoder.caps.encodeInputPictureGranularity.height,
      priv->caps.encoder.caps.supportedEncodeFeedbackFlags ? "" : " none",
      priv->caps.encoder.caps.supportedEncodeFeedbackFlags &
      VK_VIDEO_ENCODE_FEEDBACK_BITSTREAM_BUFFER_OFFSET_BIT_KHR ?
      " buffer_offset" : "",
      priv->caps.encoder.caps.supportedEncodeFeedbackFlags &
      VK_VIDEO_ENCODE_FEEDBACK_BITSTREAM_BYTES_WRITTEN_BIT_KHR ?
      " bytes_written" : "",
      priv->caps.encoder.caps.supportedEncodeFeedbackFlags &
      VK_VIDEO_ENCODE_FEEDBACK_BITSTREAM_HAS_OVERRIDES_BIT_KHR ?
      " has_overrides" : "",
      priv->caps.encoder.caps.rateControlModes &
      VK_VIDEO_ENCODE_RATE_CONTROL_MODE_CBR_BIT_KHR ? " cbr" : "",
      priv->caps.encoder.caps.rateControlModes &
      VK_VIDEO_ENCODE_RATE_CONTROL_MODE_VBR_BIT_KHR ? " vbr" : "",
      priv->caps.caps.flags ? "" : " none",
      priv->caps.caps.flags &
      VK_VIDEO_CAPABILITY_PROTECTED_CONTENT_BIT_KHR ? " protected" : "",
      priv->caps.caps.flags &
      VK_VIDEO_CAPABILITY_SEPARATE_REFERENCE_IMAGES_BIT_KHR ?
      " separate_references" : "");

  priv->layered_dpb =
      !(priv->caps.
      caps.flags & VK_VIDEO_CAPABILITY_SEPARATE_REFERENCE_IMAGES_BIT_KHR);

  /* *INDENT-OFF* */
  session_create = (VkVideoSessionCreateInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_CREATE_INFO_KHR,
    .pNext = session_create_pnext,
    .queueFamilyIndex = self->queue->family,
    .pVideoProfile = &profile->profile,
    .pictureFormat = vk_format,
    .maxCodedExtent = priv->caps.caps.maxCodedExtent,
    .referencePictureFormat = vk_format,
    .maxDpbSlots = priv->caps.caps.maxDpbSlots,
    .maxActiveReferencePictures = priv->caps.caps.maxActiveReferencePictures,
    .pStdHeaderVersion = &_vk_codec_extensions[codec_idx],
  };
  /* *INDENT-ON* */

  if (!gst_vulkan_video_session_create (&priv->session, self->queue->device,
          &priv->vk, &session_create, error))
    goto failed;

  /* check rate control mode if it was set before start */
  _rate_control_mode_validate (self, &priv->caps, &priv->rc_mode);

  priv->session_reset = TRUE;
  priv->rc_update = FALSE;
  priv->started = TRUE;

  return TRUE;

failed:
  gst_clear_object (&priv->exec);
  gst_clear_caps (&priv->profile_caps);
  return FALSE;
}

/**
 * gst_vulkan_encoder_update_video_session_parameters:
 * @self: a #GstVulkanEncoder
 * @params: a #GstVulkanEncoderParameters
 * @error: (out) (optional): an error result in case of failure
 *
 * Set the sessions parameters to be used by the encoder
 *
 * Returns: whether the encoder updated the session parameters correctly.
 *
 */
gboolean
gst_vulkan_encoder_update_video_session_parameters (GstVulkanEncoder * self,
    GstVulkanEncoderParameters * params, GError ** error)
{
  GstVulkanEncoderPrivate *priv;
  GstVulkanHandle *handle;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);
  g_return_val_if_fail (params != NULL, FALSE);

  handle =
      gst_vulkan_encoder_new_video_session_parameters (self, params, error);
  if (!handle)
    return FALSE;

  priv = gst_vulkan_encoder_get_instance_private (self);

  gst_clear_vulkan_handle (&priv->session_params);
  priv->session_params = handle;

  return TRUE;
}

/**
 * gst_vulkan_encoder_video_session_parameters_overrides:
 * @self: a #GstVulkanEncoder
 * @params: a #GstVulkanEncoderParametersOverrides
 * @feedback: (out) (optional): #GstVulkanEncoderParametersFeedback or %NULL
 * @data_size: (out) (optional): the allocated size of @data
 * @data: (out) (optional): location to store the requested overrides, use
 *     g_free() to free after use
 *
 * 42.15.1. Codec-Specific Semantics
 *
 * Implementations supporting video encode operations for any particular video
 * codec operation often support only a subset of the available encoding tools
 * defined by the corresponding video compression standards.
 *
 * … this specification allows implementations to override the value of any of
 * the codec-specific parameters,
 *
 * Returns: whether the encoder has bew sessions parameters.
 *
 */
gboolean
gst_vulkan_encoder_video_session_parameters_overrides (GstVulkanEncoder * self,
    GstVulkanEncoderParametersOverrides * params,
    GstVulkanEncoderParametersFeedback * feedback, gsize * data_size,
    gpointer * data, GError ** error)
{
  VkVideoEncodeSessionParametersGetInfoKHR video_params_info;
  VkVideoEncodeSessionParametersFeedbackInfoKHR feedback_info;
  VkResult res;
  GstVulkanEncoderPrivate *priv;
  gsize size = 0;
  gpointer param_data;
  gboolean write;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);
  if (!priv->started)
    return FALSE;

  switch (self->codec) {
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H264_BIT_KHR:
      g_return_val_if_fail (params != NULL && feedback != NULL, FALSE);
      if (params->h264.sType !=
          VK_STRUCTURE_TYPE_VIDEO_ENCODE_H264_SESSION_PARAMETERS_GET_INFO_KHR) {
        gst_vulkan_error_to_g_error (GST_VULKAN_ERROR, error,
            "Invalid parameter for H.264");
        return FALSE;
      }
      write = params->h264.writeStdPPS || params->h264.writeStdSPS;
      if (feedback) {
        feedback->h264.sType =
            VK_STRUCTURE_TYPE_VIDEO_ENCODE_H264_SESSION_PARAMETERS_FEEDBACK_INFO_KHR;
      }
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_H265_BIT_KHR:
      g_return_val_if_fail (params != NULL && feedback != NULL, FALSE);
      if (params->h265.sType !=
          VK_STRUCTURE_TYPE_VIDEO_ENCODE_H265_SESSION_PARAMETERS_GET_INFO_KHR) {
        gst_vulkan_error_to_g_error (GST_VULKAN_ERROR, error,
            "Invalid parameter for H.265");
        return FALSE;
      }
      write = params->h265.writeStdPPS || params->h265.writeStdSPS
          || params->h265.writeStdVPS;
      if (feedback) {
        feedback->h265.sType =
            VK_STRUCTURE_TYPE_VIDEO_ENCODE_H265_SESSION_PARAMETERS_FEEDBACK_INFO_KHR;
      }
      break;
    case VK_VIDEO_CODEC_OPERATION_ENCODE_AV1_BIT_KHR:
      g_return_val_if_fail (params == NULL && feedback == NULL, FALSE);
      write = TRUE;
      break;
    default:
      return FALSE;
  }

  /* *INDENT-OFF* */
  video_params_info = (VkVideoEncodeSessionParametersGetInfoKHR) {
	  .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_SESSION_PARAMETERS_GET_INFO_KHR,
		.pNext = params,
		.videoSessionParameters = priv->session_params->handle,
  };

  feedback_info = (VkVideoEncodeSessionParametersFeedbackInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_SESSION_PARAMETERS_FEEDBACK_INFO_KHR,
    .pNext = feedback,
  };
  /* *INDENT-ON* */

  res = priv->vk.GetEncodedVideoSessionParameters (self->queue->device->device,
      &video_params_info, &feedback_info, &size, NULL);
  if (!((res == VK_SUCCESS && size > 0) || res == VK_INCOMPLETE)) {
    gst_vulkan_error_to_g_error (res, error,
        "vkGetEncodedVideoSessionParametersKHR");
    return FALSE;
  }

  if (!feedback_info.hasOverrides || !data || !write || size == 0)
    return TRUE;

  GST_DEBUG_OBJECT (self, "allocating for bitstream parameters %"
      G_GSIZE_FORMAT, size);
  param_data = g_malloc (size);

  res = priv->vk.GetEncodedVideoSessionParameters (self->queue->device->device,
      &video_params_info, &feedback_info, &size, param_data);
  if (gst_vulkan_error_to_g_error (res, error,
          "vkGetEncodedVideoSessionParametersKHR") != VK_SUCCESS) {
    g_free (param_data);
    return FALSE;
  }

  if (data_size)
    *data_size = size;
  *data = param_data;

  return TRUE;
}

static gboolean
dpb_caps_is_equal (const GstCaps * a, const GstCaps * b)
{
  const GstStructure *as, *bs;
  const gchar *afmt, *bfmt;
  gint aw, ah, bw, bh;

  as = gst_caps_get_structure (a, 0);
  bs = gst_caps_get_structure (b, 0);

  if (!gst_structure_get_int (as, "width", &aw)
      || !gst_structure_get_int (as, "height", &ah)
      || !gst_structure_get_int (bs, "width", &bw)
      || !gst_structure_get_int (bs, "height", &bh))
    return FALSE;

  afmt = gst_structure_get_string (as, "format");
  bfmt = gst_structure_get_string (bs, "format");
  if (!(afmt && bfmt))
    return FALSE;

  return aw == bw && ah == bh && g_strcmp0 (afmt, bfmt) == 0;
}

/**
 * gst_vulkan_encoder_create_dpb_pool:
 * @self: a #GstVulkanEncoder
 * @caps: the #GstCaps of the DPB pool
 *
 * Instantiates an internal Vulkan image pool for driver encoders whose output
 * buffers can be used as DPB buffers.
 *
 * Returns: whether the pool was created.
 */
gboolean
gst_vulkan_encoder_create_dpb_pool (GstVulkanEncoder * self, GstCaps * caps)
{
  GstVulkanEncoderPrivate *priv;
  GstCaps *profile_caps;
  GstStructure *config;
  guint min_buffers, max_buffers;
  GstFlowReturn ret;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);
  g_return_val_if_fail (GST_IS_CAPS (caps), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (!priv->started) {
    GST_ERROR_OBJECT (self, "Encoder not started");
    return FALSE;
  }

  if (priv->dpb_pool) {
    GstCaps *old_caps = NULL;
    gboolean keep_pool;

    config = gst_buffer_pool_get_config (priv->dpb_pool);
    gst_buffer_pool_config_get_params (config, &old_caps, NULL, NULL, NULL);
    keep_pool = dpb_caps_is_equal (caps, old_caps);
    gst_structure_free (config);

    if (keep_pool) {
      GST_INFO_OBJECT (self, "Reusing existing DPB pool");
      return TRUE;
    }

    _clear_dpb_pool (self);
  }

  if (priv->layered_dpb) {
    min_buffers = max_buffers = 1;
  } else {
    min_buffers = priv->caps.caps.maxDpbSlots;
    max_buffers = 0;
  }

  priv->dpb_pool = gst_vulkan_image_buffer_pool_new (self->queue->device);

  config = gst_buffer_pool_get_config (priv->dpb_pool);
  gst_buffer_pool_config_set_params (config, caps, 1024, min_buffers,
      max_buffers);
  gst_vulkan_image_buffer_pool_config_set_allocation_params (config,
      VK_IMAGE_USAGE_VIDEO_ENCODE_DPB_BIT_KHR,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, VK_IMAGE_LAYOUT_VIDEO_ENCODE_DPB_KHR,
      VK_ACCESS_NONE_KHR);

  if (priv->layered_dpb) {
    gst_structure_set (config, "num-layers", G_TYPE_UINT,
        priv->caps.caps.maxDpbSlots, NULL);
  }
  profile_caps = gst_vulkan_encoder_profile_caps (self);
  gst_vulkan_image_buffer_pool_config_set_encode_caps (config, profile_caps);
  gst_caps_unref (profile_caps);

  if (!gst_buffer_pool_set_config (priv->dpb_pool, config)) {
    GST_ERROR_OBJECT (self, "Failed to set config on DPB pool");
    goto bail;
  }
  if (!gst_buffer_pool_set_active (priv->dpb_pool, TRUE)) {
    GST_ERROR_OBJECT (self, "Failed to activate DPB pool");
    goto bail;
  }

  if (priv->layered_dpb) {
    ret = gst_buffer_pool_acquire_buffer (priv->dpb_pool, &priv->layered_buffer,
        NULL);
    if (ret != GST_FLOW_OK) {
      GST_ERROR_OBJECT (self, "Failed to acquire layered DPB buffer (%s)",
          gst_flow_get_name (ret));
      goto bail;
    }

    priv->layered_view =
        gst_vulkan_video_image_create_view (priv->layered_buffer,
        priv->layered_dpb, FALSE, NULL);
  }

  return TRUE;

bail:
  gst_clear_object (&priv->dpb_pool);
  return FALSE;
}

static void
_setup_rate_control (GstVulkanEncoder * self, GstVulkanEncoderPicture * pic,
    GstVideoInfo * info, VkVideoEncodeRateControlInfoKHR * rc_info,
    VkVideoEncodeRateControlLayerInfoKHR * rc_layer)
{
  GstVulkanEncoderPrivate *priv;

  priv = gst_vulkan_encoder_get_instance_private (self);

  g_assert (priv->callbacks.setup_rc_pic);

  /* *INDENT-OFF* */
  *rc_info = (VkVideoEncodeRateControlInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_RATE_CONTROL_INFO_KHR,
    .rateControlMode = priv->rc_mode,
  };
  /* The layer info is always initialized because it is consumed even when
   * rate control is disabled. */
  *rc_layer = (VkVideoEncodeRateControlLayerInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_RATE_CONTROL_LAYER_INFO_KHR,
    .averageBitrate = 0, /* to be filled in callback */
    .maxBitrate = 0, /* to be filled in callback */
  };
  /* *INDENT-ON* */

  if (priv->rc_mode > VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DISABLED_BIT_KHR) {
    guint32 fps_n = GST_VIDEO_INFO_FPS_N (info);
    guint32 fps_d = GST_VIDEO_INFO_FPS_D (info);

    if (fps_n == 0 || fps_d == 0) {
      fps_n = 30;
      fps_d = 1;
    }

    rc_layer->frameRateNumerator = fps_n;
    rc_layer->frameRateDenominator = fps_d;

    rc_info->layerCount++;
    rc_info->pLayers = rc_layer;
  }

  priv->callbacks.setup_rc_pic (pic, rc_info, rc_layer,
      priv->callbacks_user_data);
}

static void
_reset_buffer_access (GstVulkanEncoder * self, GstBuffer * buffer)
{
  GstVulkanEncoderPrivate *priv =
      gst_vulkan_encoder_get_instance_private (self);
  GstVulkanBarrierImageInfo info = { 0, };
  /* assume all memories in buffer has the same barrier info */
  GstVulkanImageMemory *vk_mem =
      (GstVulkanImageMemory *) gst_buffer_peek_memory (buffer, 0);

  gst_vulkan_image_memory_lock (vk_mem);
  gst_vulkan_image_memory_peek_barrier_unlocked (vk_mem, &info);
  gst_vulkan_image_memory_unlock (vk_mem);

  gst_vulkan_operation_update_frame (priv->exec, buffer,
      info.parent.pipeline_stages, VK_ACCESS_NONE_KHR, info.image_layout, NULL);
}

static gboolean
_add_dpb_dependency_and_barrier (GstVulkanOperation * exec, GstBuffer * buffer,
    VkAccessFlags2 access)
{
  if (!gst_vulkan_operation_add_dependency_frame (exec, buffer,
          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          VK_PIPELINE_STAGE_2_VIDEO_ENCODE_BIT_KHR))
    return FALSE;

  if (!gst_vulkan_operation_add_frame_barrier (exec, buffer,
          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          VK_PIPELINE_STAGE_2_VIDEO_ENCODE_BIT_KHR, access,
          VK_IMAGE_LAYOUT_VIDEO_ENCODE_DPB_KHR, NULL))
    return FALSE;

  return TRUE;
}

/**
 * gst_vulkan_encoder_encode:
 * @self: a #GstVulkanEncoder
 * @info: the #GstVideoInfo of the @pic to process
 * @pic: a #GstVulkanEncoderPicture
 * @nb_refs: number of @ref_pics
 * @ref_pics: an array of #GstVulkanEncoderPicture
 *
 * Encode a picture according to its reference pictures.
 *
 * Returns: whether the encode process completed successfully.
 *
 */
gboolean
gst_vulkan_encoder_encode (GstVulkanEncoder * self, GstVideoInfo * info,
    GstVulkanEncoderPicture * pic, guint nb_refs,
    GstVulkanEncoderPicture ** ref_pics)
{
  GstVulkanEncoderPrivate *priv;
  GError *err = NULL;
  gboolean ret = TRUE;
  GstMemory *mem;
  int i, slot_index = -1;
  GstVulkanEncodeQueryResult *encode_res;
  VkVideoCodingControlInfoKHR coding_ctrl;
  VkVideoBeginCodingInfoKHR begin_coding;
  VkVideoEncodeInfoKHR encode_info;
  VkVideoEndCodingInfoKHR end_coding;
  VkVideoReferenceSlotInfoKHR ref_slots[37];
  GstVulkanCommandBuffer *cmd_buf;
  GstVulkanBarrierState *barriers;
  VkVideoEncodeQualityLevelInfoKHR quality_info;
  VkVideoEncodeRateControlLayerInfoKHR rc_layer;
  VkVideoEncodeRateControlInfoKHR rc_info;
  VkVideoEncodeRateControlInfoKHR *rc_expected = NULL;
  gboolean rc_changed;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);
  g_return_val_if_fail (info != NULL && pic != NULL, FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  _setup_rate_control (self, pic, info, &rc_info, &rc_layer);

  /* *INDENT-OFF* */
  quality_info = (VkVideoEncodeQualityLevelInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_QUALITY_LEVEL_INFO_KHR,
    .pNext = &rc_info,
    .qualityLevel = priv->quality,
  };
  coding_ctrl = (VkVideoCodingControlInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_CODING_CONTROL_INFO_KHR,
    .pNext = &quality_info,
    .flags = VK_VIDEO_CODING_CONTROL_ENCODE_QUALITY_LEVEL_BIT_KHR
        | VK_VIDEO_CODING_CONTROL_ENCODE_RATE_CONTROL_BIT_KHR
        | VK_VIDEO_CODING_CONTROL_RESET_BIT_KHR,
  };
  /* *INDENT-ON* */

  g_assert (pic->dpb_buffer && pic->dpb_view);
  g_assert (pic->in_buffer && pic->img_view);
  g_assert (pic->out_buffer);

  /* Attribute a free slot index to the picture to be used later as a reference.
   * The picture is kept until it remains useful to the encoding process.*/
  for (i = 0; i < priv->caps.caps.maxDpbSlots; i++) {
    if (!priv->slots[i]) {
      priv->slots[i] = pic;
      slot_index = i;
      break;
    }
  }

  /* Set the ref slots according to the pic refs to bound the video
     session encoding. It should contain all the references + 1 to book
     a new slotIndex (-1) for the current picture. */
  /* *INDENT-OFF* */
  pic->dpb = (VkVideoPictureResourceInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
    .pNext = NULL,
    .codedOffset = { 0, 0 },
    .codedExtent = {
      .width = GST_VIDEO_INFO_WIDTH (info),
      .height = GST_VIDEO_INFO_HEIGHT (info),
    },
    .baseArrayLayer = priv->layered_dpb ? slot_index : 0,
    .imageViewBinding = pic->dpb_view->view,
  };
  pic->dpb_slot = (VkVideoReferenceSlotInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
    .pNext = NULL, /* to fill in callback */
    .slotIndex = slot_index,
    .pPictureResource = &pic->dpb,
  };
  /* *INDENT-ON* */

  for (i = 0; i < nb_refs; i++)
    ref_slots[i] = ref_pics[i]->dpb_slot;

  ref_slots[nb_refs] = pic->dpb_slot;
  ref_slots[nb_refs].slotIndex = -1;

  rc_changed = priv->rc_update && !priv->session_reset;

  /* The rate control state in the begin-coding pNext chain describes the
   * state the device already has. When a change is pending, keep passing the
   * last applied state there and send the new one with the control command
   * below. */
  if (rc_changed) {
    rc_expected = &priv->active_rc_info;
  } else if (!priv->session_reset) {
    rc_expected = &rc_info;
  }

  /* Setup the begin coding structure using the reference slots */
  /* *INDENT-OFF* */
  begin_coding = (VkVideoBeginCodingInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_BEGIN_CODING_INFO_KHR,
    .pNext = rc_expected,
    .videoSession = priv->session.session->handle,
    .videoSessionParameters = priv->session_params->handle,
    .referenceSlotCount = nb_refs + 1,
    .pReferenceSlots = ref_slots,
  };
  /* *INDENT-ON* */

again:
  /* initialize the vulkan operation */
  if (!gst_vulkan_operation_begin (priv->exec, &err))
    goto bail;

  cmd_buf = priv->exec->cmd_buf;
  priv->vk.CmdBeginVideoCoding (cmd_buf->cmd, &begin_coding);

  /* 42.9. Video Coding Control
     To apply dynamic controls to the currently bound video session object such as
     quality information. This should be done when requesting a new coding contol ie
     first attempt of encoding.
   */
  if (priv->session_reset) {
    priv->vk.CmdControlVideoCoding (cmd_buf->cmd, &coding_ctrl);
  } else if (rc_changed) {
    coding_ctrl.pNext = &rc_info;
    coding_ctrl.flags = VK_VIDEO_CODING_CONTROL_ENCODE_RATE_CONTROL_BIT_KHR;
    priv->vk.CmdControlVideoCoding (cmd_buf->cmd, &coding_ctrl);
  }

  /* Peek the output memory to be used by VkVideoEncodeInfoKHR.dstBuffer */
  mem = gst_buffer_peek_memory (pic->out_buffer, 0);

  /* Setup the encode info */
  /* *INDENT-OFF* */
  encode_info = (VkVideoEncodeInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_INFO_KHR,
    .pNext = NULL, /* to fill in callback */
    .flags = 0x0,
    .dstBuffer = ((GstVulkanBufferMemory *) mem)->buffer,
    .dstBufferOffset = pic->bitstream_header_size,
    .dstBufferRange = gst_memory_get_sizes (mem, NULL, NULL),
    .srcPictureResource = (VkVideoPictureResourceInfoKHR) {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .pNext = NULL,
        .codedOffset = { 0, 0 },
        .codedExtent = {
          .width = GST_VIDEO_INFO_WIDTH (info),
          .height = GST_VIDEO_INFO_HEIGHT (info),
        },
        .baseArrayLayer = 0,
        .imageViewBinding = pic->img_view->view,
    },
    .pSetupReferenceSlot = &pic->dpb_slot,
    .referenceSlotCount = nb_refs,
    .pReferenceSlots = ref_slots,
    .precedingExternallyEncodedBytes = 0,
  };
  /* *INDENT-ON* */

  encode_info.dstBufferRange -= encode_info.dstBufferOffset;
  encode_info.dstBufferRange = GST_ROUND_DOWN_N (encode_info.dstBufferRange,
      priv->caps.caps.minBitstreamBufferSizeAlignment);

  g_assert (priv->callbacks.setup_codec_pic);
  priv->callbacks.setup_codec_pic (pic, &encode_info,
      priv->callbacks_user_data);

  if (!gst_vulkan_operation_add_dependency_frame (priv->exec, pic->in_buffer,
          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          VK_PIPELINE_STAGE_2_VIDEO_ENCODE_BIT_KHR))
    goto reset_and_error;

  _reset_buffer_access (self, pic->in_buffer);

  if (!gst_vulkan_operation_add_frame_barrier (priv->exec, pic->in_buffer,
          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          VK_PIPELINE_STAGE_2_VIDEO_ENCODE_BIT_KHR,
          VK_ACCESS_2_VIDEO_ENCODE_READ_BIT_KHR,
          VK_IMAGE_LAYOUT_VIDEO_ENCODE_SRC_KHR, NULL))
    goto reset_and_error;

  /* this also adds the layered dpb if it's the case */
  if (!_add_dpb_dependency_and_barrier (priv->exec, pic->dpb_buffer,
          VK_ACCESS_2_VIDEO_ENCODE_WRITE_BIT_KHR))
    goto reset_and_error;

  if (!priv->layered_dpb) {
    for (i = 0; i < nb_refs; i++) {
      if (!_add_dpb_dependency_and_barrier (priv->exec,
              ref_pics[i]->dpb_buffer, VK_ACCESS_2_VIDEO_ENCODE_READ_BIT_KHR))
        goto reset_and_error;
    }
  }

  barriers = gst_vulkan_operation_get_barriers (priv->exec);
  gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf,
      VK_DEPENDENCY_BY_REGION_BIT);

  gst_vulkan_operation_begin_query (priv->exec,
      (VkBaseInStructure *) & encode_info, 0);
  priv->vk.CmdEncodeVideo (cmd_buf->cmd, &encode_info);
  gst_vulkan_operation_end_query (priv->exec, 0);

  /* *INDENT-OFF* */
  end_coding = (VkVideoEndCodingInfoKHR) {
    .sType = VK_STRUCTURE_TYPE_VIDEO_END_CODING_INFO_KHR,
  };
  /* *INDENT-ON* */

  /* 41.5 4. vkCmdEndVideoCodingKHR signals the end of the recording of the
   * Vulkan Video Context, as established by vkCmdBeginVideoCodingKHR. */
  priv->vk.CmdEndVideoCoding (cmd_buf->cmd, &end_coding);

  /* Release the video access of the input picture as consumers outside of
   * the encoder do not use video stages. */
  if (!gst_vulkan_operation_add_frame_barrier (priv->exec, pic->in_buffer,
          VK_PIPELINE_STAGE_2_VIDEO_ENCODE_BIT_KHR,
          VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
          VK_ACCESS_2_MEMORY_READ_BIT, VK_IMAGE_LAYOUT_VIDEO_ENCODE_SRC_KHR,
          NULL))
    goto reset_and_error;

  if (!gst_vulkan_barrier_state_pipeline_barrier (barriers, cmd_buf, 0))
    goto reset_and_error;

  if (!gst_vulkan_operation_end (priv->exec, &err)) {
    if (g_error_matches (err, GST_VULKAN_ERROR, VK_ERROR_OUT_OF_DATE_KHR)) {
      GST_DEBUG_OBJECT (self, "Detected a synchronisation hazard, retrying");
      g_clear_error (&err);
      goto again;
    }
    GST_ERROR_OBJECT (self, "The operation did not complete properly: %s",
        err->message);
    goto bail;
  }

  if (priv->session_reset || rc_changed)
    _store_active_rc_state (priv, self->codec, &rc_info, &rc_layer);

  priv->session_reset = FALSE;
  priv->rc_update = FALSE;

  /* Wait the operation to complete or we might have a failing query */
  gst_vulkan_operation_wait (priv->exec);

  if (!gst_vulkan_operation_get_query (priv->exec, (gpointer *) & encode_res,
          &err)) {
    GST_ERROR_OBJECT (self, "Failed to query the operation: %s", err->message);
    goto bail;
  }
  if (encode_res->status == VK_QUERY_RESULT_STATUS_COMPLETE_KHR) {
    guint64 buffer_size = encode_res->data_size + pic->bitstream_header_size;
    /* Per spec, the offset of the bitstream data is always 0 for encode.
     * See: VK_KHR_video_encode_queue feedback queries */
    g_assert (encode_res->offset == 0);
    GST_INFO_OBJECT (self, "The frame %p has been encoded with size %"
        G_GUINT64_FORMAT, pic, buffer_size);
    gst_buffer_set_size (pic->out_buffer, buffer_size);
  } else {
    GST_ERROR_OBJECT (self,
        "The operation did not complete properly, query status = %d",
        encode_res->status);
    goto bail;
  }

  return ret;
bail:
  {
    if (err)
      g_error_free (err);
    return FALSE;
  }
reset_and_error:
  {
    GST_WARNING_OBJECT (self, "Failed barrier operation");
    gst_vulkan_operation_reset (priv->exec);
    return FALSE;
  }
}

static const struct
{
  VkVideoCodecOperationFlagsKHR codec;
  const char *extension;
} _vk_encoder_extension_map[] = {
  {VK_VIDEO_CODEC_OPERATION_ENCODE_H264_BIT_KHR,
      VK_KHR_VIDEO_ENCODE_H264_EXTENSION_NAME},
  {VK_VIDEO_CODEC_OPERATION_ENCODE_H265_BIT_KHR,
      VK_KHR_VIDEO_ENCODE_H265_EXTENSION_NAME},
  {VK_VIDEO_CODEC_OPERATION_ENCODE_AV1_BIT_KHR,
      VK_KHR_VIDEO_ENCODE_AV1_EXTENSION_NAME},
};

/**
 * gst_vulkan_create_encoder_from_queue:
 * @queue: a #GstVulkanQueue
 * @codec: (type guint): the VkVideoCodecOperationFlagBitsKHR to encode
 *
 * Creates a #GstVulkanEncoder object if @codec encoding is supported by @queue
 *
 * Returns: (transfer full) (nullable): the #GstVulkanEncoder object
 */
GstVulkanEncoder *
gst_vulkan_encoder_create_from_queue (GstVulkanQueue * queue, guint codec)
{
  GstVulkanPhysicalDevice *device;
  GstVulkanEncoder *encoder;
  guint i, flags, expected_flag, supported_video_ops;
  const char *extension = NULL;
  static gsize cat_gonce = 0;

  g_return_val_if_fail (GST_IS_VULKAN_QUEUE (queue), NULL);

  device = queue->device->physical_device;
  expected_flag = VK_QUEUE_VIDEO_ENCODE_BIT_KHR;
  flags = device->queue_family_props[queue->family].queueFlags;
  supported_video_ops = device->queue_family_ops[queue->family].video;

  if (g_once_init_enter (&cat_gonce)) {
    GST_DEBUG_CATEGORY_INIT (gst_vulkan_encoder_debug,
        "vulkanencoder", 0, "Vulkan device encoder");
    g_once_init_leave (&cat_gonce, TRUE);
  }

  /* XXX: sync with the meson version for vulkan video enabling */
  if (!gst_vulkan_physical_device_check_api_version (device, 1, 4, 306)) {
    GST_WARNING_OBJECT (queue,
        "Driver version [%d.%d.%d] doesn't support required video extensions",
        VK_VERSION_MAJOR (device->properties.apiVersion),
        VK_VERSION_MINOR (device->properties.apiVersion),
        VK_VERSION_PATCH (device->properties.apiVersion));
    return NULL;
  }

  for (i = 0; i < G_N_ELEMENTS (_vk_encoder_extension_map); i++) {
    if (_vk_encoder_extension_map[i].codec == codec) {
      extension = _vk_encoder_extension_map[i].extension;
      break;
    }
  }
  if (!extension) {
    GST_WARNING_OBJECT (queue, "Unsupported codec %u", codec);
    return NULL;
  }
  if ((flags & expected_flag) != expected_flag) {
    GST_WARNING_OBJECT (queue, "Queue doesn't support encoding");
    return NULL;
  }
  if ((supported_video_ops & codec) != codec) {
    GST_WARNING_OBJECT (queue, "Queue doesn't support codec encoding");
    return NULL;
  }

  if (!gst_vulkan_device_is_extension_enabled (queue->device, extension))
    return NULL;

  encoder = g_object_new (GST_TYPE_VULKAN_ENCODER, NULL);
  gst_object_ref_sink (encoder);
  encoder->queue = gst_object_ref (queue);
  encoder->codec = codec;

  return encoder;
}

void
gst_vulkan_encoder_set_callbacks (GstVulkanEncoder * self,
    GstVulkanEncoderCallbacks * callbacks, gpointer user_data,
    GDestroyNotify notify)
{
  GstVulkanEncoderPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_ENCODER (self) && callbacks);

  priv = gst_vulkan_encoder_get_instance_private (self);

  priv->callbacks = *callbacks;
  if (priv->callbacks_user_data && priv->callbacks_notify)
    priv->callbacks_notify (priv->callbacks_user_data);
  priv->callbacks_user_data = user_data;
  priv->callbacks_notify = notify;
}

/**
 * gst_vulkan_encoder_set_rc_mode:
 * @self: a #GstVulkanEncoder
 * @vk_caps: (optional): a #GstVulkanVideoCapabilities
 * @rc_mode: the rate control mode to set
 *
 * Sets the rate control mode to use in the encoding process. If @vk_caps is
 * %NULL and the encoder has already started, the current vulkan capabilities
 * are used.
 */
void
gst_vulkan_encoder_set_rc_mode (GstVulkanEncoder * self,
    const GstVulkanVideoCapabilities * vk_caps,
    VkVideoEncodeRateControlModeFlagBitsKHR rc_mode)
{
  GstVulkanEncoderPrivate *priv;

  g_return_if_fail (GST_IS_VULKAN_ENCODER (self));

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (priv->rc_mode == rc_mode)
    return;

  if (priv->started && !vk_caps)
    vk_caps = &priv->caps;

  g_return_if_fail (vk_caps);

  _rate_control_mode_validate (self, vk_caps, &rc_mode);
  if (priv->rc_mode == rc_mode)
    return;

  if (priv->started)
    priv->rc_update = TRUE;

  priv->rc_mode = rc_mode;
}

/**
 * gst_vulkan_encoder_set_quality:
 * @self: a #GstVulkanEncoder
 * @quality: quality level to set
 * @vk_profile: (optional): a #GstVulkanVideoProfile
 * @vk_caps: (optional): a #GstVulkanVideoCapabilities
 * @out_quality_props: (out caller-allocates) (optional): a
 *     #GstVulkanEncoderQualityPoperties
 * @error: (out): an error result in case of failure or %NULL
 *
 * Tries to set the @quality level. The caller can provide @vk_profile and
 * @vk_caps, but if the object is already started (the caller already called
 * gst_vulkan_encoder_start()) and either is %NULL, the internal vulkan profile
 * or vulkan capabilities are set. Also the user can get the codec specific
 * recommendations for that quality level.
 *
 * Returns: whether the quality level could be set and @error is allocated with
 *     more information.
 */
gboolean
gst_vulkan_encoder_set_quality_level (GstVulkanEncoder * self, guint32 quality,
    const GstVulkanVideoProfile * vk_profile,
    const GstVulkanVideoCapabilities * vk_caps,
    GstVulkanEncoderQualityProperties * out_quality_props, GError ** error)
{
  GstVulkanEncoderPrivate *priv;
  VkPhysicalDevice gpu;
  VkPhysicalDeviceVideoEncodeQualityLevelInfoKHR quality_info;
  VkVideoEncodeQualityLevelPropertiesKHR quality_props;
  VkResult res;

  g_return_val_if_fail (GST_IS_VULKAN_ENCODER (self), FALSE);

  priv = gst_vulkan_encoder_get_instance_private (self);

  if (priv->started && !vk_profile)
    vk_profile = &priv->profile;
  if (priv->started && !vk_caps)
    vk_caps = &priv->caps;

  g_return_val_if_fail (vk_profile && vk_caps, FALSE);

  if (quality >= vk_caps->encoder.caps.maxQualityLevels) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_FORMAT_NOT_SUPPORTED,
        "Quality Level %u is not valid", quality);
    return FALSE;
  }

  {
    /* *INDENT-OFF* */
    quality_info = (VkPhysicalDeviceVideoEncodeQualityLevelInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VIDEO_ENCODE_QUALITY_LEVEL_INFO_KHR,
      .pVideoProfile = &vk_profile->profile,
      .qualityLevel = quality,
    };
    quality_props = (VkVideoEncodeQualityLevelPropertiesKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_ENCODE_QUALITY_LEVEL_PROPERTIES_KHR,
      .pNext = out_quality_props,
      .preferredRateControlMode = priv->rc_mode,
    };
    /* *INDENT-ON* */
  }

  if (!_populate_function_table (self)) {
    g_set_error (error, GST_VULKAN_ERROR, VK_ERROR_INITIALIZATION_FAILED,
        "Couldn't load Vulkan Video functions");
    return FALSE;
  }

  gpu = gst_vulkan_device_get_physical_device (self->queue->device);
  res = priv->vk.GetPhysicalDeviceVideoEncodeQualityLevelProperties (gpu,
      &quality_info, &quality_props);
  if (gst_vulkan_error_to_g_error (res, error,
          "vkGetPhysicalDeviceVideoEncodeQualityLevelPropertiesKHR")
      != VK_SUCCESS)
    return FALSE;

  priv->quality = quality;
  return TRUE;
}

GType
gst_vulkan_encoder_rate_control_mode_get_type (void)
{
  static GType type = 0;

  if (type == 0) {
    /* *INDENT-OFF* */
    static const GEnumValue values[] = {
      { VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DEFAULT_KHR,
        "Driver's default", "default" },
      { VK_VIDEO_ENCODE_RATE_CONTROL_MODE_DISABLED_BIT_KHR,
        "Constant quantizer", "cqp" },
      { VK_VIDEO_ENCODE_RATE_CONTROL_MODE_CBR_BIT_KHR,
        "Constant bitrate", "cbr" },
      { VK_VIDEO_ENCODE_RATE_CONTROL_MODE_VBR_BIT_KHR,
        "Variable bitrate", "vbr" },
      { 0, }
    };
    /* *INDENT-ON* */

    type = g_enum_register_static ("GstVulkanEncoderRateControlMode", values);
  }
  return type;
}

/* GStreamer
 * Copyright (C) 2024 Seungha Yang <seungha@centricular.com>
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

#include "gstd3d12encoder.h"
#include "gstd3d12encoderbufferpool.h"
#include <gst/base/gstqueuearray.h>
#include <directx/d3dx12.h>
#include <wrl.h>
#include <memory>
#include <vector>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <atomic>

/* *INDENT-OFF* */
using namespace Microsoft::WRL;
/* *INDENT-ON* */

GST_DEBUG_CATEGORY_STATIC (gst_d3d12_encoder_debug);
#define GST_CAT_DEFAULT gst_d3d12_encoder_debug

enum
{
  PROP_0,
  PROP_ADAPTER_LUID,
  PROP_DEVICE_ID,
  PROP_VENDOR_ID,
  PROP_ASYNC_DEPTH,
  PROP_QUALITY_VS_SPEED,
};

#define DEFAULT_ASYNC_DEPTH 2
#define DEFAULT_QUALITY_VS_SPEED -1

struct EncoderOutputData
{
  GstVideoCodecFrame *frame = nullptr;
  GstD3D12EncoderBuffer *buffer = nullptr;
  guint64 fence_val = 0;
};

/* *INDENT-OFF* */
struct EncoderSessionData
{
  EncoderSessionData ()
  {
    output_queue = gst_vec_deque_new_for_struct (sizeof (EncoderOutputData),
        16);
  }

  ~EncoderSessionData ()
  {
    if (upload_pool)
      gst_buffer_pool_set_active (upload_pool, FALSE);
    gst_clear_object (&upload_pool);
    gst_clear_object (&encoder_pool);
    gst_vec_deque_free (output_queue);
  }

  ComPtr<ID3D12VideoEncoder> encoder;
  ComPtr<ID3D12VideoEncoderHeap> heap;

  std::mutex queue_lock;
  std::condition_variable queue_cond;
  GstVecDeque *output_queue;

  GstD3D12EncoderBufferPool *encoder_pool = nullptr;
  GstBufferPool *upload_pool = nullptr;
};

struct EncoderCmdData
{
  ~EncoderCmdData ()
  {
    if (queue)
      gst_d3d12_cmd_queue_fence_wait (queue, G_MAXUINT64);

    gst_clear_object (&ca_pool);
    gst_clear_object (&queue);
  }

  ComPtr<ID3D12VideoDevice3> video_device;
  ComPtr<ID3D12VideoEncodeCommandList2> cl;
  GstD3D12CmdQueue *queue = nullptr;
  GstD3D12CmdAllocPool *ca_pool = nullptr;
  guint64 fence_val = 0;
};

struct GstD3D12EncoderPrivate
{
  GstD3D12EncoderPrivate ()
  {
    fence_data_pool = gst_d3d12_fence_data_pool_new ();
  }

  ~GstD3D12EncoderPrivate ()
  {
    gst_clear_object (&fence_data_pool);
    g_clear_pointer (&input_state, gst_video_codec_state_unref);
  }

  guint gop_size = 0;
  guint bframes = 0;
  guint64 gop_position = 0;
  guint64 display_order = 0;
  std::vector<GstD3D12EncoderFrame> pending;
  GstClockTime last_ref_pts = GST_CLOCK_TIME_NONE;
  GstClockTime frame_duration = 0;

  GstD3D12EncoderConfig config = { };
  D3D12_VIDEO_ENCODER_DESC encoder_desc = { };
  D3D12_VIDEO_ENCODER_HEAP_DESC heap_desc = { };
  D3D12_FEATURE_DATA_VIDEO_ENCODER_RESOURCE_REQUIREMENTS resource_req = { };

  GstVideoCodecState *input_state = nullptr;

  std::vector<D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA> subregions;

  std::unique_ptr<EncoderCmdData> cmd;
  std::unique_ptr<EncoderSessionData> session;
  GThread *output_thread = nullptr;
  GstD3D12FenceDataPool *fence_data_pool;
  std::atomic<GstFlowReturn> last_flow = { GST_FLOW_OK };
  std::atomic<bool> flushing = { false };
  std::atomic<guint> async_depth = { DEFAULT_ASYNC_DEPTH };
  guint active_async_depth = DEFAULT_ASYNC_DEPTH;
  std::atomic<gint> quality_vs_speed = { DEFAULT_QUALITY_VS_SPEED };
  guint selected_quality = 0;
  D3D12_VIDEO_ENCODER_RATE_CONTROL_CQP1 cqp = { };
  D3D12_VIDEO_ENCODER_RATE_CONTROL_CBR1 cbr = { };
  D3D12_VIDEO_ENCODER_RATE_CONTROL_VBR1 vbr = { };
  D3D12_VIDEO_ENCODER_RATE_CONTROL_QVBR1 qvbr = { };
  bool array_of_textures = false;
  D3D12_FEATURE_DATA_FORMAT_INFO format_info = { };
};
/* *INDENT-ON* */

static void gst_d3d12_encoder_finalize (GObject * object);
static void gst_d3d12_encoder_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec);
static void gst_d3d12_encoder_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec);

static void gst_d3d12_encoder_set_context (GstElement * element,
    GstContext * context);
static gboolean gst_d3d12_encoder_open (GstVideoEncoder * encoder);
static gboolean gst_d3d12_encoder_start (GstVideoEncoder * encoder);
static gboolean gst_d3d12_encoder_stop (GstVideoEncoder * encoder);
static gboolean gst_d3d12_encoder_close (GstVideoEncoder * encoder);
static gboolean gst_d3d12_encoder_sink_query (GstVideoEncoder * encoder,
    GstQuery * query);
static gboolean gst_d3d12_encoder_src_query (GstVideoEncoder * encoder,
    GstQuery * query);
static gboolean gst_d3d12_encoder_propose_allocation (GstVideoEncoder * encoder,
    GstQuery * query);
static gboolean gst_d3d12_encoder_set_format (GstVideoEncoder * encoder,
    GstVideoCodecState * state);
static GstFlowReturn gst_d3d12_encoder_handle_frame (GstVideoEncoder * encoder,
    GstVideoCodecFrame * frame);
static GstFlowReturn gst_d3d12_encoder_finish (GstVideoEncoder * encoder);
static gboolean gst_d3d12_encoder_flush (GstVideoEncoder * encoder);

#define gst_d3d12_encoder_parent_class parent_class
G_DEFINE_ABSTRACT_TYPE_WITH_CODE (GstD3D12Encoder,
    gst_d3d12_encoder, GST_TYPE_VIDEO_ENCODER,
    GST_DEBUG_CATEGORY_INIT (gst_d3d12_encoder_debug,
        "d3d12encoder", 0, "d3d12encoder"));

static void
gst_d3d12_encoder_class_init (GstD3D12EncoderClass * klass)
{
  auto object_class = G_OBJECT_CLASS (klass);
  auto element_class = GST_ELEMENT_CLASS (klass);
  auto encoder_class = GST_VIDEO_ENCODER_CLASS (klass);
  auto read_only_params = (GParamFlags) (GST_PARAM_DOC_SHOW_DEFAULT |
      G_PARAM_READABLE | G_PARAM_STATIC_STRINGS);

  object_class->finalize = gst_d3d12_encoder_finalize;
  object_class->set_property = gst_d3d12_encoder_set_property;
  object_class->get_property = gst_d3d12_encoder_get_property;

  g_object_class_install_property (object_class, PROP_ADAPTER_LUID,
      g_param_spec_int64 ("adapter-luid", "Adapter LUID",
          "DXGI Adapter LUID (Locally Unique Identifier) of created device",
          G_MININT64, G_MAXINT64, 0, read_only_params));
  g_object_class_install_property (object_class, PROP_DEVICE_ID,
      g_param_spec_uint ("device-id", "Device Id",
          "DXGI Device ID", 0, G_MAXUINT32, 0, read_only_params));
  g_object_class_install_property (object_class, PROP_VENDOR_ID,
      g_param_spec_uint ("vendor-id", "Vendor Id",
          "DXGI Vendor ID", 0, G_MAXUINT32, 0, read_only_params));

  /**
   * GstD3D12Encoder:async-depth:
   *
   * Number of in-flight GPU commands which can be scheduled without
   * synchronization (0 = unlimited)
   *
   * Since: 1.30
   */
  g_object_class_install_property (object_class, PROP_ASYNC_DEPTH,
      g_param_spec_uint ("async-depth", "Async Depth",
          "Number of in-flight GPU commands which can be scheduled without "
          "synchronization (0 = unlimited)", 0, G_MAXINT, DEFAULT_ASYNC_DEPTH,
          (GParamFlags) (G_PARAM_READWRITE |
              GST_PARAM_MUTABLE_READY | G_PARAM_STATIC_STRINGS)));

  /**
   * GstD3D12Encoder:quality-vs-speed:
   *
   * Trade off encoding speed for quality. The requested value is mapped
   * to the nearest level supported by the driver. Use -1 for the driver
   * default.
   *
   * Since: 1.30
   */
  g_object_class_install_property (object_class, PROP_QUALITY_VS_SPEED,
      g_param_spec_int ("quality-vs-speed", "Quality vs Speed",
          "Quality and speed tradeoff (0 = fastest, 100 = highest quality, "
          "-1 = driver default)", -1, 100, DEFAULT_QUALITY_VS_SPEED,
          (GParamFlags) (G_PARAM_READWRITE |
              GST_PARAM_MUTABLE_READY | G_PARAM_STATIC_STRINGS)));

  element_class->set_context =
      GST_DEBUG_FUNCPTR (gst_d3d12_encoder_set_context);

  encoder_class->open = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_open);
  encoder_class->start = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_start);
  encoder_class->stop = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_stop);
  encoder_class->close = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_close);
  encoder_class->sink_query = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_sink_query);
  encoder_class->src_query = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_src_query);
  encoder_class->propose_allocation =
      GST_DEBUG_FUNCPTR (gst_d3d12_encoder_propose_allocation);
  encoder_class->set_format = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_set_format);
  encoder_class->handle_frame =
      GST_DEBUG_FUNCPTR (gst_d3d12_encoder_handle_frame);
  encoder_class->finish = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_finish);
  encoder_class->flush = GST_DEBUG_FUNCPTR (gst_d3d12_encoder_flush);

  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER, (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER_RATE_CONTROL,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER_RATE_CONTROL_SUPPORT,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER_SUBREGION_LAYOUT,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER_SUBREGION_LAYOUT_SUPPORT,
      (GstPluginAPIFlags) 0);
  gst_type_mark_as_plugin_api (GST_TYPE_D3D12_ENCODER_SEI_INSERT_MODE,
      (GstPluginAPIFlags) 0);
}

static void
gst_d3d12_encoder_init (GstD3D12Encoder * self)
{
  self->priv = new GstD3D12EncoderPrivate ();
}

static void
gst_d3d12_encoder_finalize (GObject * object)
{
  auto self = GST_D3D12_ENCODER (object);

  delete self->priv;
  gst_clear_object (&self->device);

  G_OBJECT_CLASS (parent_class)->finalize (object);
}

static void
gst_d3d12_encoder_set_property (GObject * object, guint prop_id,
    const GValue * value, GParamSpec * pspec)
{
  auto self = GST_D3D12_ENCODER (object);
  auto priv = self->priv;

  switch (prop_id) {
    case PROP_ASYNC_DEPTH:
      priv->async_depth = g_value_get_uint (value);
      break;
    case PROP_QUALITY_VS_SPEED:
      priv->quality_vs_speed = g_value_get_int (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_d3d12_encoder_get_property (GObject * object, guint prop_id,
    GValue * value, GParamSpec * pspec)
{
  auto self = GST_D3D12_ENCODER (object);
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);
  auto priv = self->priv;

  switch (prop_id) {
    case PROP_ADAPTER_LUID:
      g_value_set_int64 (value, klass->adapter_luid);
      break;
    case PROP_DEVICE_ID:
      g_value_set_uint (value, klass->device_id);
      break;
    case PROP_VENDOR_ID:
      g_value_set_uint (value, klass->vendor_id);
      break;
    case PROP_ASYNC_DEPTH:
      g_value_set_uint (value, priv->async_depth.load ());
      break;
    case PROP_QUALITY_VS_SPEED:
      g_value_set_int (value, priv->quality_vs_speed.load ());
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, prop_id, pspec);
      break;
  }
}

static void
gst_d3d12_encoder_set_context (GstElement * element, GstContext * context)
{
  auto self = GST_D3D12_ENCODER (element);
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);

  gst_d3d12_handle_set_context_for_adapter_luid (element, context,
      klass->adapter_luid, &self->device);

  GST_ELEMENT_CLASS (parent_class)->set_context (element, context);
}

static gboolean
gst_d3d12_encoder_open (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);
  HRESULT hr;
  ComPtr < ID3D12VideoDevice3 > video_device;

  priv->active_async_depth = priv->async_depth.load ();

  if (!gst_d3d12_ensure_element_data_for_adapter_luid (GST_ELEMENT_CAST (self),
          klass->adapter_luid, &self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't get device");
    return FALSE;
  }

  auto device = gst_d3d12_device_get_device_handle (self->device);
  hr = device->QueryInterface (IID_PPV_ARGS (&video_device));
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "ID3D12VideoDevice3 interface is unavailable");
    return FALSE;
  }

  D3D12_COMMAND_QUEUE_DESC queue_desc = { };
  queue_desc.Type = D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE;

  auto cmd = std::make_unique < EncoderCmdData > ();
  cmd->queue = gst_d3d12_cmd_queue_new (device, &queue_desc,
      D3D12_FENCE_FLAG_NONE, priv->active_async_depth);
  if (!cmd->queue) {
    GST_ERROR_OBJECT (self, "Couldn't create command queue");
    return FALSE;
  }

  cmd->ca_pool = gst_d3d12_cmd_alloc_pool_new (device,
      D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE);
  cmd->video_device = video_device;

  priv->cmd = std::move (cmd);

  return TRUE;
}

static gboolean
gst_d3d12_encoder_start (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;

  GST_DEBUG_OBJECT (self, "Start");

  if (!priv->cmd) {
    GST_ERROR_OBJECT (self, "Command data is not configured");
    return FALSE;
  }

  priv->display_order = 0;
  priv->last_ref_pts = GST_CLOCK_TIME_NONE;
  priv->last_flow = GST_FLOW_OK;

  return TRUE;
}

static void
gst_d3d12_encoder_drain (GstD3D12Encoder * self, gboolean locked)
{
  auto priv = self->priv;

  GST_DEBUG_OBJECT (self, "Draining");

  /* *INDENT-OFF* */
  for (auto & pending : priv->pending)
    gst_video_encoder_release_frame (GST_VIDEO_ENCODER (self), pending.frame);
  /* *INDENT-ON* */

  priv->pending.clear ();

  /* Unlock stream-lock so that output thread can push pending data
   * from output thread */
  if (locked)
    GST_VIDEO_ENCODER_STREAM_UNLOCK (self);

  if (priv->cmd) {
    GST_DEBUG_OBJECT (self, "Waiting for command finish %" G_GUINT64_FORMAT,
        priv->cmd->fence_val);
    gst_d3d12_cmd_queue_fence_wait (priv->cmd->queue, priv->cmd->fence_val);
  }

  if (priv->session && priv->output_thread) {
    GST_DEBUG_OBJECT (self, "Sending empty task");
    auto empty_data = EncoderOutputData ();
    std::lock_guard < std::mutex > lk (priv->session->queue_lock);
    gst_vec_deque_push_tail_struct (priv->session->output_queue, &empty_data);
    priv->session->queue_cond.notify_one ();
  }

  g_clear_pointer (&priv->output_thread, g_thread_join);

  if (locked)
    GST_VIDEO_ENCODER_STREAM_LOCK (self);

  GST_DEBUG_OBJECT (self, "Drained");
}

static gboolean
gst_d3d12_encoder_stop (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;

  GST_DEBUG_OBJECT (self, "Stop");

  gst_d3d12_encoder_drain (self, FALSE);
  priv->session = nullptr;

  return TRUE;
}

static gboolean
gst_d3d12_encoder_close (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;

  GST_DEBUG_OBJECT (self, "Close");

  gst_d3d12_encoder_drain (self, FALSE);
  priv->session = nullptr;
  priv->cmd = nullptr;

  gst_clear_object (&self->device);

  return TRUE;
}

static gboolean
gst_d3d12_encoder_handle_query (GstD3D12Encoder * self, GstQuery * query)
{
  switch (GST_QUERY_TYPE (query)) {
    case GST_QUERY_CONTEXT:
      return gst_d3d12_handle_context_query (GST_ELEMENT (self),
          query, self->device);
    default:
      break;
  }

  return FALSE;
}

static gboolean
gst_d3d12_encoder_sink_query (GstVideoEncoder * encoder, GstQuery * query)
{
  auto self = GST_D3D12_ENCODER (encoder);

  if (gst_d3d12_encoder_handle_query (self, query))
    return TRUE;

  return GST_VIDEO_ENCODER_CLASS (parent_class)->sink_query (encoder, query);
}

static gboolean
gst_d3d12_encoder_src_query (GstVideoEncoder * encoder, GstQuery * query)
{
  auto self = GST_D3D12_ENCODER (encoder);

  if (gst_d3d12_encoder_handle_query (self, query))
    return TRUE;

  return GST_VIDEO_ENCODER_CLASS (parent_class)->src_query (encoder, query);
}

static GstBufferPool *
gst_d3d12_encoder_create_upload_pool (GstD3D12Encoder * self,
    GstVideoFormat format)
{
  auto priv = self->priv;
  GstVideoInfo info;

  gst_video_info_set_format (&info, format,
      priv->config.resolution.Width, priv->config.resolution.Height);
  auto caps = gst_video_info_to_caps (&info);
  auto pool = gst_d3d12_buffer_pool_new (self->device);
  auto config = gst_buffer_pool_get_config (pool);

  auto params = gst_d3d12_allocation_params_new (self->device, &info,
      GST_D3D12_ALLOCATION_FLAG_DEFAULT,
      D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS |
      D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_HEAP_FLAG_NONE);
  gst_buffer_pool_config_set_d3d12_allocation_params (config, params);
  gst_d3d12_allocation_params_free (params);
  gst_buffer_pool_config_set_params (config, caps, info.size, 0, 0);
  gst_caps_unref (caps);

  if (!gst_buffer_pool_set_config (pool, config)) {
    GST_ERROR_OBJECT (self, "Set config failed");
    gst_object_unref (pool);
    return nullptr;
  }

  if (!gst_buffer_pool_set_active (pool, TRUE)) {
    GST_ERROR_OBJECT (self, "Set active failed");
    gst_object_unref (pool);
    return nullptr;
  }

  return pool;
}

static gboolean
gst_d3d12_encoder_propose_allocation (GstVideoEncoder * encoder,
    GstQuery * query)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;
  GstCaps *caps;
  GstVideoInfo info;

  gst_query_parse_allocation (query, &caps, nullptr);
  if (!caps) {
    GST_WARNING_OBJECT (self, "null caps in query");
    return FALSE;
  }

  if (!gst_video_info_from_caps (&info, caps)) {
    GST_WARNING_OBJECT (self, "Failed to convert caps into info");
    return FALSE;
  }

  auto features = gst_caps_get_features (caps, 0);
  gboolean is_d3d12 = FALSE;
  GstBufferPool *pool;
  if (gst_caps_features_contains (features,
          GST_CAPS_FEATURE_MEMORY_D3D12_MEMORY)) {
    GST_DEBUG_OBJECT (self, "Upstream supports d3d12 memory");
    pool = gst_d3d12_buffer_pool_new (self->device);
    is_d3d12 = TRUE;
  } else {
    pool = gst_video_buffer_pool_new ();
  }

  if (!pool) {
    GST_ERROR_OBJECT (self, "Couldn't create buffer pool");
    return FALSE;
  }

  auto config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_add_option (config, GST_BUFFER_POOL_OPTION_VIDEO_META);

  if (is_d3d12) {
    GstVideoAlignment align;

    gst_video_alignment_reset (&align);
    align.padding_right = priv->config.resolution.Width - info.width;
    align.padding_bottom = priv->config.resolution.Height - info.height;

    auto params = gst_d3d12_allocation_params_new (self->device, &info,
        GST_D3D12_ALLOCATION_FLAG_DEFAULT,
        D3D12_RESOURCE_FLAG_ALLOW_SIMULTANEOUS_ACCESS |
        D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_HEAP_FLAG_NONE);
    gst_d3d12_allocation_params_alignment (params, &align);
    gst_buffer_pool_config_set_d3d12_allocation_params (config, params);
    gst_d3d12_allocation_params_free (params);
  } else {
    gst_buffer_pool_config_add_option (config,
        GST_BUFFER_POOL_OPTION_VIDEO_ALIGNMENT);
  }

  guint size = GST_VIDEO_INFO_SIZE (&info);
  guint min_buffers = priv->active_async_depth;
  if (priv->config.max_bframes)
    min_buffers = MAX (1u, min_buffers) + priv->config.max_bframes;
  gst_buffer_pool_config_set_params (config, caps, size, min_buffers, 0);

  if (!gst_buffer_pool_set_config (pool, config)) {
    GST_ERROR_OBJECT (self, "Failed to set pool config");
    gst_object_unref (pool);
    return FALSE;
  }

  config = gst_buffer_pool_get_config (pool);
  gst_buffer_pool_config_get_params (config, nullptr, &size, nullptr, nullptr);
  gst_structure_free (config);

  gst_query_add_allocation_pool (query, pool, size, min_buffers, 0);
  gst_query_add_allocation_meta (query, GST_VIDEO_META_API_TYPE, nullptr);
  gst_object_unref (pool);

  return TRUE;
}

/* *INDENT-OFF* */
template <typename T>
static inline T
align_up (T value, T alignment)
{
  return ((value + alignment - 1) / alignment) * alignment;
}
/* *INDENT-ON* */

static guint
gst_d3d12_encoder_get_bitstream_size (GstD3D12Encoder * self)
{
  auto priv = self->priv;
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);
  const auto & config = priv->config;
  /* magic number! */
  const guint64 min_bound = 1024 * 1024 * 8;
  auto size = klass->get_bitstream_size (self, &config);

  size = MAX (size, min_bound);

  if (config.rate_control.Mode == D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR) {
    const auto & fps = config.rate_control.TargetFrameRate;
    guint64 cbr_size = gst_util_uint64_scale_ceil (config.cbr.TargetBitRate,
        fps.Denominator, (guint64) fps.Numerator * 4);
    size = MAX (size, cbr_size);
  }

  guint64 alignment =
      MAX (1, priv->resource_req.CompressedBitstreamBufferAccessAlignment);
  size += config.max_subregions * (alignment - 1);
  size = align_up (size, alignment);

  if (size > G_MAXUINT) {
    GST_ERROR_OBJECT (self, "Invalid bitstream buffer size %" G_GUINT64_FORMAT,
        size);
    return 0;
  }

  return (guint) size;
}

static GstD3D12EncoderBufferPool *
gst_d3d12_encoder_create_buffer_pool (GstD3D12Encoder * self,
    guint bitstream_size)
{
  auto priv = self->priv;
  const auto & resource_req = priv->resource_req;
  guint resolved_metadata_size = sizeof (D3D12_VIDEO_ENCODER_OUTPUT_METADATA)
      + sizeof (D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA) *
      priv->config.max_subregions;
  guint alignment = MAX (1, resource_req.EncoderMetadataBufferAccessAlignment);

  resolved_metadata_size = align_up (resolved_metadata_size, alignment);

  GST_DEBUG_OBJECT (self, "Creating encoder buffer pool, bitstream size %u",
      bitstream_size);

  return gst_d3d12_encoder_buffer_pool_new (self->device,
      resource_req.MaxEncoderOutputMetadataBufferSize,
      resolved_metadata_size, bitstream_size, priv->active_async_depth);
}

static gboolean
gst_d3d12_encoder_set_format (GstVideoEncoder * encoder,
    GstVideoCodecState * state)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);

  if (gst_d3d12_encoder_finish (encoder) != GST_FLOW_OK)
    return FALSE;

  priv->session = nullptr;

  g_clear_pointer (&priv->input_state, gst_video_codec_state_unref);
  priv->input_state = gst_video_codec_state_ref (state);

  priv->last_flow = GST_FLOW_OK;
  priv->config = { };
  priv->config.quality_vs_speed = priv->quality_vs_speed.load ();

  GST_DEBUG_OBJECT (self, "Set format with caps %" GST_PTR_FORMAT, state->caps);

  if (!klass->new_sequence (self, priv->cmd->video_device.Get (), state,
          &priv->config)) {
    GST_ERROR_OBJECT (self, "Couldn't accept new sequence");
    return FALSE;
  }

  g_assert (priv->config.max_subregions > 0);

  if (priv->display_order == 0) {
    gst_video_encoder_set_min_pts (encoder,
        priv->config.max_bframes ? 1000 * 60 * 60 *
        GST_SECOND : GST_CLOCK_TIME_NONE);
  }

  const auto & fps = priv->config.rate_control.TargetFrameRate;
  priv->frame_duration = gst_util_uint64_scale (GST_SECOND, fps.Denominator,
      fps.Numerator);
  auto latency = priv->bframes * priv->frame_duration;
  gst_video_encoder_set_latency (encoder, latency, latency);

  auto & config = priv->config;
  auto flags = config.support_flags;

  GST_DEBUG_OBJECT (self, "Encoder caps, "
      "rate-control-reconfig: %d, resolution-reconfig: %d, "
      "vbv-size: %d, frame-analysis: %d, texture-arrays: %d, delta-qp: %d, "
      "subregion-reconfig: %d, qp-range: %d, initial-qp: %d, "
      "max-frame-size: %d, gop-reconfigure: %d, me-precision-limit: %d",
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_RECONFIGURATION_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (RESOLUTION_RECONFIGURATION_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_VBV_SIZE_CONFIG_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_FRAME_ANALYSIS_AVAILABLE)),
      has_flag (flags,
          SUPPORT_FLAG (RECONSTRUCTED_FRAMES_REQUIRE_TEXTURE_ARRAYS)),
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_DELTA_QP_AVAILABLE)),
      has_flag (flags,
          SUPPORT_FLAG (SUBREGION_LAYOUT_RECONFIGURATION_AVAILABLE)),
      has_flag (flags,
          SUPPORT_FLAG (RATE_CONTROL_ADJUSTABLE_QP_RANGE_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_INITIAL_QP_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (RATE_CONTROL_MAX_FRAME_SIZE_AVAILABLE)),
      has_flag (flags, SUPPORT_FLAG (SEQUENCE_GOP_RECONFIGURATION_AVAILABLE)),
      has_flag (flags,
          SUPPORT_FLAG (MOTION_ESTIMATION_PRECISION_MODE_LIMIT_AVAILABLE)));

  auto video_device = priv->cmd->video_device;

  auto & resource_req = priv->resource_req;
  resource_req.Codec = klass->codec;
  resource_req.Profile = config.profile_desc;
  resource_req.InputFormat = config.encoder_format;
  resource_req.PictureTargetResolution = config.resolution;
  auto hr = video_device->CheckFeatureSupport
      (D3D12_FEATURE_VIDEO_ENCODER_RESOURCE_REQUIREMENTS,
      &resource_req, sizeof (resource_req));
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't query resource requirement");
    return FALSE;
  }

  if (has_flag (flags,
          SUPPORT_FLAG (RECONSTRUCTED_FRAMES_REQUIRE_TEXTURE_ARRAYS))) {
    GST_DEBUG_OBJECT (self, "Device requires texture array");
    priv->array_of_textures = false;
  } else {
    GST_DEBUG_OBJECT (self, "Device supports array of textures");
    priv->array_of_textures = true;
  }

  auto device = gst_d3d12_device_get_device_handle (self->device);
  priv->format_info.Format = config.encoder_format;
  hr = device->CheckFeatureSupport (D3D12_FEATURE_FORMAT_INFO,
      &priv->format_info, sizeof (priv->format_info));
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't query format info");
    return FALSE;
  }

  auto session = std::make_unique < EncoderSessionData > ();

  auto & desc = priv->encoder_desc;
  desc = { };
  desc.EncodeCodec = klass->codec;
  desc.EncodeProfile = config.profile_desc;
  desc.InputFormat = priv->format_info.Format;
  desc.CodecConfiguration = config.codec_config;
  desc.MaxMotionEstimationPrecision =
      D3D12_VIDEO_ENCODER_MOTION_ESTIMATION_PRECISION_MODE_MAXIMUM;

  hr = video_device->CreateVideoEncoder (&desc,
      IID_PPV_ARGS (&session->encoder));
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't create encoder");
    return FALSE;
  }

  auto & heap_desc = priv->heap_desc;
  heap_desc = { };
  heap_desc.EncodeCodec = klass->codec;
  heap_desc.EncodeProfile = config.profile_desc;
  heap_desc.EncodeLevel = config.level;
  heap_desc.ResolutionsListCount = 1;
  heap_desc.pResolutionList = &config.resolution;
  hr = video_device->CreateVideoEncoderHeap (&heap_desc,
      IID_PPV_ARGS (&session->heap));
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't create encoder heap");
    return FALSE;
  }

  guint bitstream_size = gst_d3d12_encoder_get_bitstream_size (self);
  if (!bitstream_size)
    return FALSE;

  session->encoder_pool =
      gst_d3d12_encoder_create_buffer_pool (self, bitstream_size);
  if (!session->encoder_pool)
    return FALSE;

  session->upload_pool = gst_d3d12_encoder_create_upload_pool (self,
      GST_VIDEO_INFO_FORMAT (&state->info));
  if (!session->upload_pool)
    return FALSE;

  priv->session = std::move (session);

  return TRUE;
}

static GstBuffer *
gst_d3d12_encoder_upload_frame (GstD3D12Encoder * self, GstBuffer * buffer)
{
  auto priv = self->priv;
  const auto info = &priv->input_state->info;
  GstBuffer *upload = nullptr;

  auto mem = gst_buffer_peek_memory (buffer, 0);
  if (gst_is_d3d12_memory (mem)) {
    auto dmem = GST_D3D12_MEMORY_CAST (mem);
    if (gst_d3d12_device_is_equal (dmem->device, self->device)) {
      GstMapInfo map_info;
      if (!gst_memory_map (mem, &map_info, GST_MAP_READ_D3D12)) {
        GST_ERROR_OBJECT (self, "Couldn't map memory");
        return nullptr;
      }

      gst_memory_unmap (mem, &map_info);

      auto resource = gst_d3d12_memory_get_resource_handle (dmem);
      auto desc = GetDesc (resource);
      if (desc.Width >= (UINT64) priv->config.resolution.Width &&
          desc.Height >= priv->config.resolution.Height) {
        return gst_buffer_ref (buffer);
      }
    }
  }

  gst_buffer_pool_acquire_buffer (priv->session->upload_pool, &upload, nullptr);
  if (!upload) {
    GST_ERROR_OBJECT (self, "Couldn't acquire buffer");
    return nullptr;
  }

  if (!gst_d3d12_buffer_copy_into (upload, buffer, info)) {
    GST_ERROR_OBJECT (self, "Couldn't copy input buffer");
    gst_buffer_unref (upload);
    return nullptr;
  }

  /* Upload data written by the system memory fallback. */
  GstMapInfo map_info;
  mem = gst_buffer_peek_memory (upload, 0);
  if (!gst_memory_map (mem, &map_info, GST_MAP_READ_D3D12)) {
    GST_ERROR_OBJECT (self, "Couldn't map memory");
    gst_buffer_unref (upload);
    return nullptr;
  }

  gst_memory_unmap (mem, &map_info);

  return upload;
}

static void
gst_d3d12_encoder_build_command (GstD3D12Encoder * self,
    const D3D12_VIDEO_ENCODER_ENCODEFRAME_INPUT_ARGUMENTS * in_args,
    const D3D12_VIDEO_ENCODER_ENCODEFRAME_OUTPUT_ARGUMENTS * out_args,
    const D3D12_VIDEO_ENCODER_RESOLVE_METADATA_INPUT_ARGUMENTS * meta_in_args,
    const D3D12_VIDEO_ENCODER_RESOLVE_METADATA_OUTPUT_ARGUMENTS * meta_out_args,
    GstD3D12FenceData * fence_data,
    ID3D12VideoEncodeCommandList2 * command_list)
{
  auto priv = self->priv;
  const auto & format_info = priv->format_info;
  auto array_of_textures = priv->array_of_textures;

  std::vector < D3D12_RESOURCE_BARRIER > pre_enc_barrier;
  std::vector < D3D12_RESOURCE_BARRIER > post_enc_barrier;

  pre_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::Transition (in_args->pInputFrame,
          D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ));
  post_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::Transition (in_args->pInputFrame,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ, D3D12_RESOURCE_STATE_COMMON));

  /* Reference picture barriers */
  if (in_args->PictureControlDesc.ReferenceFrames.NumTexture2Ds > 0) {
    if (array_of_textures) {
      for (UINT i = 0;
          i < in_args->PictureControlDesc.ReferenceFrames.NumTexture2Ds; i++) {
        auto ref_pic =
            in_args->PictureControlDesc.ReferenceFrames.ppTexture2Ds[i];
        ref_pic->AddRef ();
        gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_COM (ref_pic));
        pre_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
            Transition (ref_pic, D3D12_RESOURCE_STATE_COMMON,
                D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ));
        post_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
            Transition (ref_pic, D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ,
                D3D12_RESOURCE_STATE_COMMON));
      }
    } else {
      auto ref_pic =
          in_args->PictureControlDesc.ReferenceFrames.ppTexture2Ds[0];
      ref_pic->AddRef ();
      gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_COM (ref_pic));
      auto ref_pic_desc = GetDesc (ref_pic);

      for (UINT i = 0;
          i < in_args->PictureControlDesc.ReferenceFrames.NumTexture2Ds; i++) {
        UINT mip_slice, plane_slice, array_slice;
        D3D12DecomposeSubresource (in_args->PictureControlDesc.
            ReferenceFrames.pSubresources[i], ref_pic_desc.MipLevels,
            ref_pic_desc.DepthOrArraySize, mip_slice, array_slice, plane_slice);

        for (UINT plane = 0; plane < format_info.PlaneCount; plane++) {
          UINT subresource = D3D12CalcSubresource (mip_slice, array_slice,
              plane, ref_pic_desc.MipLevels,
              ref_pic_desc.DepthOrArraySize);

          pre_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
              Transition (ref_pic, D3D12_RESOURCE_STATE_COMMON,
                  D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ, subresource));
          post_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
              Transition (ref_pic, D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ,
                  D3D12_RESOURCE_STATE_COMMON, subresource));
        }
      }
    }
  }

  /* Reconstructed picture barries */
  if (out_args->ReconstructedPicture.pReconstructedPicture) {
    out_args->ReconstructedPicture.pReconstructedPicture->AddRef ();
    gst_d3d12_fence_data_push (fence_data,
        FENCE_NOTIFY_COM (out_args->
            ReconstructedPicture.pReconstructedPicture));

    if (array_of_textures) {
      pre_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
          Transition (out_args->ReconstructedPicture.pReconstructedPicture,
              D3D12_RESOURCE_STATE_COMMON,
              D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE));

      post_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
          Transition (out_args->ReconstructedPicture.pReconstructedPicture,
              D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE,
              D3D12_RESOURCE_STATE_COMMON));
    } else {
      auto recon_pic_desc =
          GetDesc (out_args->ReconstructedPicture.pReconstructedPicture);
      UINT mip_slice, plane_slice, array_slice;

      D3D12DecomposeSubresource (out_args->
          ReconstructedPicture.ReconstructedPictureSubresource,
          recon_pic_desc.MipLevels, recon_pic_desc.DepthOrArraySize, mip_slice,
          array_slice, plane_slice);

      for (UINT plane = 0; plane < format_info.PlaneCount; plane++) {
        UINT subresource = D3D12CalcSubresource (mip_slice, array_slice,
            plane, recon_pic_desc.MipLevels,
            recon_pic_desc.DepthOrArraySize);

        pre_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
            Transition (out_args->ReconstructedPicture.pReconstructedPicture,
                D3D12_RESOURCE_STATE_COMMON,
                D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE, subresource));

        post_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
            Transition (out_args->ReconstructedPicture.pReconstructedPicture,
                D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE,
                D3D12_RESOURCE_STATE_COMMON, subresource));
      }
    }
  }

  pre_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::Transition (out_args->Bitstream.
          pBuffer, D3D12_RESOURCE_STATE_COMMON,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE));
  pre_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::
      Transition (out_args->EncoderOutputMetadata.pBuffer,
          D3D12_RESOURCE_STATE_COMMON,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE));

  command_list->ResourceBarrier (pre_enc_barrier.size (),
      pre_enc_barrier.data ());

  auto encoder = priv->session->encoder;
  auto heap = priv->session->heap;

  command_list->EncodeFrame (encoder.Get (), heap.Get (), in_args, out_args);
  gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_COM (encoder.Detach ()));
  gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_COM (heap.Detach ()));

  post_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::Transition (out_args->Bitstream.
          pBuffer, D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE,
          D3D12_RESOURCE_STATE_COMMON));
  post_enc_barrier.
      push_back (CD3DX12_RESOURCE_BARRIER::
      Transition (out_args->EncoderOutputMetadata.pBuffer,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ));
  post_enc_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
      Transition (meta_out_args->ResolvedLayoutMetadata.pBuffer,
          D3D12_RESOURCE_STATE_COMMON,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE));

  command_list->ResourceBarrier (post_enc_barrier.size (),
      post_enc_barrier.data ());

  command_list->ResolveEncoderOutputMetadata (meta_in_args, meta_out_args);

  std::vector < D3D12_RESOURCE_BARRIER > post_resolve_barrier;
  post_resolve_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
      Transition (out_args->EncoderOutputMetadata.pBuffer,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_READ, D3D12_RESOURCE_STATE_COMMON));
  post_resolve_barrier.push_back (CD3DX12_RESOURCE_BARRIER::
      Transition (meta_out_args->ResolvedLayoutMetadata.pBuffer,
          D3D12_RESOURCE_STATE_VIDEO_ENCODE_WRITE,
          D3D12_RESOURCE_STATE_COMMON));

  command_list->ResourceBarrier (post_resolve_barrier.size (),
      post_resolve_barrier.data ());
}

static gboolean
gst_d3d12_encoder_resolve_bitstream (GstD3D12Encoder * self,
    ID3D12Resource * resolved_metadata, ID3D12Resource * bitstream,
    GstBuffer * output)
{
  auto priv = self->priv;
  guint8 *map_data;
  HRESULT hr;

  g_assert (output);

  CD3DX12_RANGE zero_range (0, 0);

  hr = resolved_metadata->Map (0, nullptr, (void **) &map_data);
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't map metadata");
    return FALSE;
  }

  D3D12_VIDEO_ENCODER_OUTPUT_METADATA output_meta =
      *((D3D12_VIDEO_ENCODER_OUTPUT_METADATA *) map_data);
  GST_TRACE_OBJECT (self,
      "EncodeErrorFlags: %" G_GUINT64_FORMAT ", "
      "EncodeStats.AverageQP: %" G_GUINT64_FORMAT ", "
      "EncodeStats.IntraCodingUnitsCount: %" G_GUINT64_FORMAT ", "
      "EncodeStats.InterCodingUnitsCount: %" G_GUINT64_FORMAT ", "
      "EncodeStats.SkipCodingUnitsCount: %" G_GUINT64_FORMAT ", "
      "EncodeStats.AverageMotionEstimationXDirection: %" G_GUINT64_FORMAT ", "
      "EncodeStats.AverageMotionEstimationYDirection: %" G_GUINT64_FORMAT ", "
      "EncodedBitstreamWrittenBytesCount: %" G_GUINT64_FORMAT ", "
      "WrittenSubregionsCount: %" G_GUINT64_FORMAT,
      output_meta.EncodeErrorFlags,
      output_meta.EncodeStats.AverageQP,
      output_meta.EncodeStats.IntraCodingUnitsCount,
      output_meta.EncodeStats.InterCodingUnitsCount,
      output_meta.EncodeStats.SkipCodingUnitsCount,
      output_meta.EncodeStats.AverageMotionEstimationXDirection,
      output_meta.EncodeStats.AverageMotionEstimationYDirection,
      output_meta.EncodedBitstreamWrittenBytesCount,
      output_meta.WrittenSubregionsCount);

  if (output_meta.WrittenSubregionsCount == 0 ||
      output_meta.EncodedBitstreamWrittenBytesCount == 0) {
    GST_ERROR_OBJECT (self, "No written data");
    resolved_metadata->Unmap (0, &zero_range);

    return FALSE;
  }

  if (output_meta.EncodeErrorFlags !=
      D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_NO_ERROR) {
    if ((output_meta.EncodeErrorFlags &
            D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_CODEC_PICTURE_CONTROL_NOT_SUPPORTED)
        != 0) {
      GST_ERROR_OBJECT (self, "Picture control not supported");
    }

    if ((output_meta.EncodeErrorFlags &
            D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_SUBREGION_LAYOUT_CONFIGURATION_NOT_SUPPORTED)
        != 0) {
      GST_ERROR_OBJECT (self, "Subregion layout not supported");
    }

    if ((output_meta.EncodeErrorFlags &
            D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_INVALID_REFERENCE_PICTURES) !=
        0) {
      GST_ERROR_OBJECT (self, "Invalid reference picture");
    }

    if ((output_meta.EncodeErrorFlags &
            D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_RECONFIGURATION_REQUEST_NOT_SUPPORTED)
        != 0) {
      GST_ERROR_OBJECT (self, "Reconfigure not supported");
    }

    if ((output_meta.EncodeErrorFlags &
            D3D12_VIDEO_ENCODER_ENCODE_ERROR_FLAG_INVALID_METADATA_BUFFER_SOURCE)
        != 0) {
      GST_ERROR_OBJECT (self, "Invalid metadata buffer source");
    }
    resolved_metadata->Unmap (0, &zero_range);

    return FALSE;
  }

  map_data += sizeof (D3D12_VIDEO_ENCODER_OUTPUT_METADATA);
  priv->subregions.clear ();
  UINT64 total_subregion_size = 0;
  UINT64 source_offset = 0;
  for (guint i = 0; i < output_meta.WrittenSubregionsCount; i++) {
    auto subregion =
        *((D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA *) map_data);

    GST_TRACE_OBJECT (self, "Subregion %d, bSize: %" G_GUINT64_FORMAT ", "
        "bStartOffset: %" G_GUINT64_FORMAT ", bHeaderSize: %" G_GUINT64_FORMAT,
        i, subregion.bSize, subregion.bStartOffset, subregion.bHeaderSize);

    if (subregion.bStartOffset > subregion.bSize) {
      GST_ERROR_OBJECT (self, "Subregion padding exceeds subregion size");
      resolved_metadata->Unmap (0, &zero_range);
      return FALSE;
    }

    auto padded_size = subregion.bSize;
    subregion.bSize -= subregion.bStartOffset;
    subregion.bStartOffset += source_offset;
    source_offset += padded_size;

    priv->subregions.push_back (subregion);
    total_subregion_size += subregion.bSize;
    map_data += sizeof (D3D12_VIDEO_ENCODER_FRAME_SUBREGION_METADATA);
  }

  resolved_metadata->Unmap (0, &zero_range);

  hr = bitstream->Map (0, nullptr, (void **) &map_data);
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't map bitstream");
    return FALSE;
  }

  auto mem = gst_allocator_alloc (nullptr, total_subregion_size, nullptr);
  GstMapInfo map_info;

  gst_memory_map (mem, &map_info, GST_MAP_WRITE);
  auto data = (guint8 *) map_info.data;
  for (size_t i = 0; i < priv->subregions.size (); i++) {
    const auto & subregion = priv->subregions[i];
    memcpy (data, map_data + subregion.bStartOffset, subregion.bSize);
    data += subregion.bSize;
  }
  gst_memory_unmap (mem, &map_info);
  bitstream->Unmap (0, &zero_range);

  gst_buffer_append_memory (output, mem);

  return TRUE;
}

static gpointer
gst_d3d12_encoder_output_loop (GstD3D12Encoder * self)
{
  auto priv = self->priv;
  auto encoder = GST_VIDEO_ENCODER (self);

  GST_DEBUG_OBJECT (self, "Entering output thread");

  while (true) {
    EncoderOutputData output_data;
    {
      GST_LOG_OBJECT (self, "Waiting for output data");
      std::unique_lock < std::mutex > lk (priv->session->queue_lock);
      while (gst_vec_deque_is_empty (priv->session->output_queue))
        priv->session->queue_cond.wait (lk);

      output_data = *((EncoderOutputData *)
          gst_vec_deque_pop_head_struct (priv->session->output_queue));
    }

    if (!output_data.frame) {
      GST_DEBUG_OBJECT (self, "Got terminate data");
      break;
    }

    GST_LOG_OBJECT (self, "Processing output %" G_GUINT64_FORMAT,
        output_data.fence_val);

    gst_d3d12_cmd_queue_fence_wait (priv->cmd->queue, output_data.fence_val);

    if (priv->flushing) {
      GST_DEBUG_OBJECT (self, "We are flushing");
      gst_d3d12_encoder_buffer_unref (output_data.buffer);
      gst_video_encoder_release_frame (encoder, output_data.frame);
    } else if (priv->last_flow == GST_FLOW_OK) {
      ComPtr < ID3D12Resource > resolved_metadata;
      ComPtr < ID3D12Resource > bitstream;

      gst_d3d12_encoder_buffer_get_resolved_metadata (output_data.buffer,
          &resolved_metadata);
      gst_d3d12_encoder_buffer_get_bitstream (output_data.buffer, &bitstream);

      auto frame = output_data.frame;
      if (!frame->output_buffer)
        frame->output_buffer = gst_buffer_new ();

      auto resolve_ret = gst_d3d12_encoder_resolve_bitstream (self,
          resolved_metadata.Get (),
          bitstream.Get (), frame->output_buffer);
      gst_d3d12_encoder_buffer_unref (output_data.buffer);

      if (!resolve_ret) {
        GST_ERROR_OBJECT (self, "Couldn't resolve bitstream buffer");
        priv->last_flow = GST_FLOW_ERROR;
        gst_video_encoder_release_frame (encoder, frame);
      } else {
        priv->last_flow = gst_video_encoder_finish_frame (encoder, frame);
        if (priv->last_flow != GST_FLOW_OK) {
          GST_WARNING_OBJECT (self, "Last flow was %s",
              gst_flow_get_name (priv->last_flow));
        }
      }
    } else {
      GST_DEBUG_OBJECT (self, "Dropping framem last flow return was %s",
          gst_flow_get_name (priv->last_flow));
      gst_d3d12_encoder_buffer_unref (output_data.buffer);
      gst_video_encoder_release_frame (encoder, output_data.frame);
    }
  }

  GST_DEBUG_OBJECT (self, "Leaving output thread");

  return nullptr;
}

template < typename T > static void
gst_d3d12_encoder_init_support_query (T & query,
    const GstD3D12EncoderConfig & config,
    const D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT * support,
    D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE layout)
{
  query.Codec = support->Codec;
  query.InputFormat = support->InputFormat;
  query.CodecConfiguration = support->CodecConfiguration;
  query.CodecGopSequence = support->CodecGopSequence;
  query.IntraRefresh = support->IntraRefresh;
  query.SubregionFrameEncoding = layout;
  query.SubregionFrameEncodingData = config.layout;
  query.ResolutionsListCount = 1;
  query.pResolutionList = &config.resolution;
  query.MaxReferenceFramesInDPB = support->MaxReferenceFramesInDPB;
  query.SuggestedProfile = support->SuggestedProfile;
}

static gboolean
gst_d3d12_encoder_check_frame_analysis (GstD3D12Encoder * self,
    const D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT * support,
    D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE layout)
{
  auto priv = self->priv;
  auto & config = priv->config;
  D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT2 query = { };
  D3D12_FEATURE_DATA_VIDEO_ENCODER_RESOLUTION_SUPPORT_LIMITS1 limits = { };
  gst_d3d12_encoder_init_support_query (query, config, support, layout);
  query.RateControl = config.effective_rate_control;
  query.RateControl.Flags |=
      D3D12_VIDEO_ENCODER_RATE_CONTROL_FLAG_ENABLE_FRAME_ANALYSIS;
  query.SuggestedLevel = support->SuggestedLevel;
  query.pResolutionDependentSupport = &limits;
  query.FrameAnalysis.Enabled = TRUE;
  query.FrameAnalysis.Pow2DownscaleFactor = 0;

  auto hr = priv->cmd->video_device->CheckFeatureSupport
      (D3D12_FEATURE_VIDEO_ENCODER_SUPPORT2, &query, sizeof (query));
  if (SUCCEEDED (hr)) {
    if (!has_flag (query.SupportFlags, SUPPORT_FLAG (GENERAL_SUPPORT_OK)) ||
        !has_flag (query.SupportFlags,
            SUPPORT_FLAG (RATE_CONTROL_FRAME_ANALYSIS_AVAILABLE)) ||
        query.ValidationFlags != D3D12_VIDEO_ENCODER_VALIDATION_FLAG_NONE) {
      return FALSE;
    }

    auto required = ANALYSIS_FLAG (INTRACODED_FRAME_SUPPORTED);
    if (priv->gop_size != 1)
      required |= ANALYSIS_FLAG (UNIDIR_INTER_FRAME_SUPPORTED);
    if (priv->bframes)
      required |= ANALYSIS_FLAG (BIDIR_INTER_FRAME_SUPPORTED);

    GST_DEBUG_OBJECT (self, "Frame analysis flags 0x%x, required 0x%x",
        limits.FrameAnalysis.SupportFlags, required);
    if (!has_flag (limits.FrameAnalysis.SupportFlags, required))
      return FALSE;

    if (query.Codec == D3D12_VIDEO_ENCODER_CODEC_H264) {
      *config.level.pH264LevelSetting = *query.SuggestedLevel.pH264LevelSetting;
    } else {
      *config.level.pHEVCLevelSetting = *query.SuggestedLevel.pHEVCLevelSetting;
    }
    return TRUE;
  }

  GST_DEBUG_OBJECT (self, "SUPPORT2 query failed, hr: 0x%x", (guint) hr);

  /* Legacy queries do not report per-picture support. NVIDIA drivers
   * can report frame analysis support but fail to encode B-frames */
  return priv->bframes == 0;
}

static gboolean
gst_d3d12_encoder_set_quality_vs_speed (GstD3D12Encoder * self,
    const D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT * support,
    D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE layout)
{
  auto priv = self->priv;
  auto & config = priv->config;
  auto video_device = priv->cmd->video_device.Get ();
  D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT1 query = { };
  D3D12_FEATURE_DATA_VIDEO_ENCODER_RESOLUTION_SUPPORT_LIMITS limits = { };

  gst_d3d12_encoder_init_support_query (query, config, support, layout);
  query.RateControl = config.rate_control;
  query.pResolutionDependentSupport = &limits;
  query.SuggestedLevel = config.level;

  /* *INDENT-OFF* */
  auto check_support = [&] () {
    auto hr = video_device->CheckFeatureSupport
        (D3D12_FEATURE_VIDEO_ENCODER_SUPPORT1, &query, sizeof (query));
    return SUCCEEDED (hr) &&
        has_flag (query.SupportFlags, SUPPORT_FLAG (GENERAL_SUPPORT_OK)) &&
        query.ValidationFlags == D3D12_VIDEO_ENCODER_VALIDATION_FLAG_NONE;
  };
  /* *INDENT-ON* */

  if (!check_support () ||
      !has_flag (query.SupportFlags,
          SUPPORT_FLAG (RATE_CONTROL_EXTENSION1_SUPPORT)) ||
      !has_flag (query.SupportFlags,
          SUPPORT_FLAG (RATE_CONTROL_QUALITY_VS_SPEED_AVAILABLE))) {
    return FALSE;
  }

  auto max_quality = query.MaxQualityVsSpeed;
  guint quality = gst_util_uint64_scale_round (config.quality_vs_speed,
      max_quality, 100);
  auto & rc = query.RateControl;
  auto & params = rc.ConfigParams;

  /* The extended structures start with the original rate control fields. */
  switch (rc.Mode) {
    case D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CQP:
      memcpy (&priv->cqp, &config.cqp, sizeof (config.cqp));
      priv->cqp.QualityVsSpeed = quality;
      params.DataSize = sizeof (priv->cqp);
      params.pConfiguration_CQP1 = &priv->cqp;
      break;
    case D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR:
      memcpy (&priv->cbr, &config.cbr, sizeof (config.cbr));
      priv->cbr.QualityVsSpeed = quality;
      params.DataSize = sizeof (priv->cbr);
      params.pConfiguration_CBR1 = &priv->cbr;
      break;
    case D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_VBR:
      memcpy (&priv->vbr, &config.vbr, sizeof (config.vbr));
      priv->vbr.QualityVsSpeed = quality;
      params.DataSize = sizeof (priv->vbr);
      params.pConfiguration_VBR1 = &priv->vbr;
      break;
    case D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_QVBR:
      memcpy (&priv->qvbr, &config.qvbr, sizeof (config.qvbr));
      priv->qvbr.QualityVsSpeed = quality;
      params.DataSize = sizeof (priv->qvbr);
      params.pConfiguration_QVBR1 = &priv->qvbr;
      break;
    default:
      return FALSE;
  }

  rc.Flags |= D3D12_VIDEO_ENCODER_RATE_CONTROL_FLAG_ENABLE_EXTENSION1_SUPPORT |
      D3D12_VIDEO_ENCODER_RATE_CONTROL_FLAG_ENABLE_QUALITY_VS_SPEED;
  if (!check_support ())
    return FALSE;

  GST_INFO_OBJECT (self, "Quality vs speed: requested %d, selected %u of %u",
      config.quality_vs_speed, quality, max_quality);
  priv->selected_quality = quality;
  config.effective_rate_control = rc;
  return TRUE;
}

void
gst_d3d12_encoder_configure_rate_control (GstD3D12Encoder * self,
    const D3D12_FEATURE_DATA_VIDEO_ENCODER_SUPPORT * support,
    D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE layout,
    D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAGS * seq_flags)
{
  if (seq_flags && *seq_flags == D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE)
    return;

  auto priv = self->priv;
  auto & config = priv->config;
  auto prev_flags = config.effective_rate_control.Flags;
  auto prev_quality = priv->selected_quality;

  /* Keep the original parameters for subsequent legacy support queries. */
  config.effective_rate_control = config.rate_control;
  if (config.quality_vs_speed < 0 ||
      !gst_d3d12_encoder_set_quality_vs_speed (self, support, layout)) {
    if (config.quality_vs_speed >= 0) {
      GST_WARNING_OBJECT (self,
          "Driver does not support quality vs speed control");
    }

    /* Use the level suggested for the original rate control configuration. */
    const auto & level = support->SuggestedLevel;
    if (support->Codec == D3D12_VIDEO_ENCODER_CODEC_H264) {
      *config.level.pH264LevelSetting = *level.pH264LevelSetting;
    } else {
      *config.level.pHEVCLevelSetting = *level.pHEVCLevelSetting;
    }
  }

  /* A GOP change can enable or disable B-frames, which affects
   * whether frame analysis can be used */
  auto & flags = config.effective_rate_control.Flags;
  if (config.frame_analysis) {
    if (!has_flag (support->SupportFlags,
            SUPPORT_FLAG (RATE_CONTROL_FRAME_ANALYSIS_AVAILABLE))) {
      GST_INFO_OBJECT (self, "Frame analysis is not supported");
    } else if (gst_d3d12_encoder_check_frame_analysis (self, support, layout)) {
      flags |= D3D12_VIDEO_ENCODER_RATE_CONTROL_FLAG_ENABLE_FRAME_ANALYSIS;
      GST_INFO_OBJECT (self, "Frame analysis is enabled as requested");
    } else {
      GST_WARNING_OBJECT (self,
          "Disabling frame analysis for the current encoder configuration");
    }
  }

  if (seq_flags && (prev_flags != flags ||
          prev_quality != priv->selected_quality)) {
    *seq_flags |= D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_RATE_CONTROL_CHANGE;
  }
}

GstD3D12EncoderPicStruct
gst_d3d12_encoder_get_pic_struct (const GstVideoInfo * info, GstBuffer * buffer)
{
  auto order = GST_VIDEO_INFO_FIELD_ORDER (info);
  if (GST_VIDEO_INFO_INTERLACE_MODE (info) == GST_VIDEO_INTERLACE_MODE_MIXED) {
    if (!GST_BUFFER_FLAG_IS_SET (buffer, GST_VIDEO_BUFFER_FLAG_INTERLACED))
      return GST_D3D12_ENCODER_PIC_STRUCT_FRAME;

    order = GST_VIDEO_FIELD_ORDER_UNKNOWN;
  }

  bool tff = order == GST_VIDEO_FIELD_ORDER_TOP_FIELD_FIRST;
  if (order == GST_VIDEO_FIELD_ORDER_UNKNOWN)
    tff = GST_BUFFER_FLAG_IS_SET (buffer, GST_VIDEO_BUFFER_FLAG_TFF);

  return tff ? GST_D3D12_ENCODER_PIC_STRUCT_TOP_BOTTOM :
      GST_D3D12_ENCODER_PIC_STRUCT_BOTTOM_TOP;
}

guint
gst_d3d12_encoder_reset_gop (GstD3D12Encoder * encoder, guint gop_size)
{
  auto priv = encoder->priv;

  priv->gop_size = gop_size;
  priv->gop_position = 0;

  /* Reserve the first and last pictures in the GOP as references
   * for B-frames. */
  priv->bframes = priv->config.max_bframes;
  if (gop_size > 0)
    priv->bframes = MIN (priv->bframes, gop_size > 2 ? gop_size - 2 : 0);

  return priv->bframes;
}

static gboolean
gst_d3d12_encoder_check_needs_new_session (D3D12_VIDEO_ENCODER_SUPPORT_FLAGS
    support_flags, D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAGS seq_flags)
{
  bool rc_updated = has_flag (seq_flags,
      D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_RATE_CONTROL_CHANGE);
  bool can_rc_update = has_flag (support_flags,
      SUPPORT_FLAG (RATE_CONTROL_RECONFIGURATION_AVAILABLE));
  if (rc_updated && !can_rc_update)
    return TRUE;

  bool layout_updated = has_flag (seq_flags,
      D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_SUBREGION_LAYOUT_CHANGE);
  bool can_layout_update = has_flag (support_flags,
      SUPPORT_FLAG (SUBREGION_LAYOUT_RECONFIGURATION_AVAILABLE));
  if (layout_updated && !can_layout_update)
    return TRUE;

  bool gop_updated = has_flag (seq_flags,
      D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_GOP_SEQUENCE_CHANGE);
  bool can_gop_update = has_flag (support_flags,
      SUPPORT_FLAG (SEQUENCE_GOP_RECONFIGURATION_AVAILABLE));
  if (gop_updated && !can_gop_update)
    return TRUE;

  return FALSE;
}

static GstFlowReturn
gst_d3d12_encoder_encode_frame (GstD3D12Encoder * self,
    const GstD3D12EncoderFrame * enc_frame,
    D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAGS seq_flags,
    gboolean need_new_session, guint prev_max_subregions)
{
  auto encoder = GST_VIDEO_ENCODER (self);
  auto priv = self->priv;
  auto & config = priv->config;
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);
  auto frame = enc_frame->frame;

  auto upload = gst_d3d12_encoder_upload_frame (self, frame->input_buffer);
  if (!upload) {
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  GstD3D12FenceData *fence_data;
  gst_d3d12_fence_data_pool_acquire (priv->fence_data_pool, &fence_data);
  gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_MINI_OBJECT (upload));

  GstD3D12CmdAlloc *gst_ca;
  if (!gst_d3d12_cmd_alloc_pool_acquire (priv->cmd->ca_pool, &gst_ca)) {
    GST_ERROR_OBJECT (self, "Couldn't acquire command allocator");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  gst_d3d12_fence_data_push (fence_data, FENCE_NOTIFY_MINI_OBJECT (gst_ca));

  auto ca = gst_d3d12_cmd_alloc_get_handle (gst_ca);
  auto hr = ca->Reset ();
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't reset command allocator");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  if (!priv->cmd->cl) {
    auto device = gst_d3d12_device_get_device_handle (self->device);
    hr = device->CreateCommandList (0, D3D12_COMMAND_LIST_TYPE_VIDEO_ENCODE,
        ca, nullptr, IID_PPV_ARGS (&priv->cmd->cl));
  } else {
    hr = priv->cmd->cl->Reset (ca);
  }

  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't reset command list");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  auto video_device = priv->cmd->video_device.Get ();
  D3D12_VIDEO_ENCODER_ENCODEFRAME_INPUT_ARGUMENTS in_args = { };
  D3D12_VIDEO_ENCODER_ENCODEFRAME_OUTPUT_ARGUMENTS out_args = { };
  D3D12_VIDEO_ENCODER_RESOLVE_METADATA_INPUT_ARGUMENTS meta_in_args = { };
  D3D12_VIDEO_ENCODER_RESOLVE_METADATA_OUTPUT_ARGUMENTS meta_out_args = { };
  in_args.SequenceControlDesc.Flags = seq_flags;
  if (!klass->start_frame (self, enc_frame, &in_args.SequenceControlDesc,
          &in_args.PictureControlDesc, &out_args.ReconstructedPicture,
          &config)) {
    GST_ERROR_OBJECT (self, "Start frame failed");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  if (need_new_session) {
    GST_DEBUG_OBJECT (self, "Need new encoding session");
    in_args.SequenceControlDesc.Flags =
        D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE;

    priv->session->encoder = nullptr;
    priv->session->heap = nullptr;

    auto & desc = priv->encoder_desc;
    desc.EncodeCodec = klass->codec;
    desc.EncodeProfile = config.profile_desc;
    desc.InputFormat = priv->format_info.Format;
    desc.CodecConfiguration = config.codec_config;
    desc.MaxMotionEstimationPrecision =
        D3D12_VIDEO_ENCODER_MOTION_ESTIMATION_PRECISION_MODE_MAXIMUM;

    hr = video_device->CreateVideoEncoder (&desc,
        IID_PPV_ARGS (&priv->session->encoder));
    if (!gst_d3d12_result (hr, self->device)) {
      GST_ERROR_OBJECT (self, "Couldn't create encoder");
      gst_d3d12_fence_data_unref (fence_data);
      gst_video_encoder_release_frame (encoder, frame);
      return GST_FLOW_ERROR;
    }

    auto & heap_desc = priv->heap_desc;
    heap_desc.EncodeCodec = klass->codec;
    heap_desc.EncodeProfile = config.profile_desc;
    heap_desc.EncodeLevel = config.level;
    heap_desc.ResolutionsListCount = 1;
    heap_desc.pResolutionList = &config.resolution;
    hr = video_device->CreateVideoEncoderHeap (&heap_desc,
        IID_PPV_ARGS (&priv->session->heap));
    if (!gst_d3d12_result (hr, self->device)) {
      GST_ERROR_OBJECT (self, "Couldn't create encoder heap");
      gst_d3d12_fence_data_unref (fence_data);
      gst_video_encoder_release_frame (encoder, frame);
      return GST_FLOW_ERROR;
    }
  }

  auto bitstream_size = gst_d3d12_encoder_get_bitstream_size (self);
  if (!bitstream_size) {
    klass->end_frame (self);
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  auto prev_bitstream_size =
      gst_d3d12_encoder_buffer_pool_get_size (priv->session->encoder_pool);
  if (prev_max_subregions != config.max_subregions ||
      bitstream_size > prev_bitstream_size) {
    bitstream_size = MAX (bitstream_size, prev_bitstream_size);

    auto pool = gst_d3d12_encoder_create_buffer_pool (self, bitstream_size);
    if (!pool) {
      GST_ERROR_OBJECT (self, "Couldn't create encoder buffer pool");
      klass->end_frame (self);
      gst_d3d12_fence_data_unref (fence_data);
      gst_video_encoder_release_frame (encoder, frame);
      return GST_FLOW_ERROR;
    }

    GST_DEBUG_OBJECT (self,
        "Replacing encoder buffer pool, subregions %u -> %u, "
        "bitstream size %u -> %u", prev_max_subregions, config.max_subregions,
        prev_bitstream_size, bitstream_size);

    gst_clear_object (&priv->session->encoder_pool);
    priv->session->encoder_pool = pool;
  }

  GstD3D12EncoderBuffer *encoder_buf;
  GST_VIDEO_ENCODER_STREAM_UNLOCK (self);
  if (!gst_d3d12_encoder_buffer_pool_acquire (priv->session->encoder_pool,
          &encoder_buf)) {
    GST_ERROR_OBJECT (self, "Couldn't acquire bitstream buffer");
    GST_VIDEO_ENCODER_STREAM_LOCK (self);
    klass->end_frame (self);
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }
  GST_VIDEO_ENCODER_STREAM_LOCK (self);

  gst_d3d12_fence_data_push (fence_data,
      FENCE_NOTIFY_MINI_OBJECT (encoder_buf));

  ComPtr < ID3D12Resource > metadata;
  ComPtr < ID3D12Resource > resolved_metadata;
  ComPtr < ID3D12Resource > bitstream;
  gst_d3d12_encoder_buffer_get_metadata (encoder_buf, &metadata);
  gst_d3d12_encoder_buffer_get_resolved_metadata (encoder_buf,
      &resolved_metadata);
  gst_d3d12_encoder_buffer_get_bitstream (encoder_buf, &bitstream);

  auto mem = (GstD3D12Memory *) gst_buffer_peek_memory (upload, 0);
  auto resource = gst_d3d12_memory_get_resource_handle (mem);

  in_args.pInputFrame = resource;
  in_args.InputFrameSubresource = 0;
  in_args.CurrentFrameBitstreamMetadataSize = 0;

  out_args.Bitstream.pBuffer = bitstream.Get ();
  out_args.Bitstream.FrameStartOffset = 0;
  out_args.EncoderOutputMetadata.pBuffer = metadata.Get ();
  out_args.EncoderOutputMetadata.Offset = 0;

  meta_in_args.EncoderCodec = klass->codec;
  meta_in_args.EncoderProfile = config.profile_desc;
  meta_in_args.EncoderInputFormat = config.encoder_format;
  meta_in_args.EncodedPictureEffectiveResolution = config.resolution;
  meta_in_args.HWLayoutMetadata.pBuffer = metadata.Get ();
  meta_in_args.HWLayoutMetadata.Offset = 0;

  meta_out_args.ResolvedLayoutMetadata.pBuffer = resolved_metadata.Get ();
  meta_out_args.ResolvedLayoutMetadata.Offset = 0;

  auto cl = priv->cmd->cl;
  gst_d3d12_encoder_build_command (self, &in_args, &out_args, &meta_in_args,
      &meta_out_args, fence_data, cl.Get ());
  hr = cl->Close ();

  klass->end_frame (self);

  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't close command list");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  ComPtr < ID3D12Fence > fence_to_wait;
  guint64 fence_val_to_wait = 0;
  if (gst_d3d12_memory_get_fence (mem, &fence_to_wait, &fence_val_to_wait)) {
    gst_d3d12_cmd_queue_execute_wait (priv->cmd->queue,
        fence_to_wait.Get (), fence_val_to_wait);
  }

  ID3D12CommandList *cmd_list[] = { cl.Get () };
  hr = gst_d3d12_cmd_queue_execute_command_lists (priv->cmd->queue,
      1, cmd_list, &priv->cmd->fence_val);
  if (!gst_d3d12_result (hr, self->device)) {
    GST_ERROR_OBJECT (self, "Couldn't execute command list");
    gst_d3d12_fence_data_unref (fence_data);
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  gst_d3d12_cmd_queue_set_notify (priv->cmd->queue, priv->cmd->fence_val,
      fence_data, (GDestroyNotify) gst_d3d12_fence_data_unref);

  auto output_data = EncoderOutputData ();
  output_data.frame = frame;
  output_data.buffer = gst_d3d12_encoder_buffer_ref (encoder_buf);
  output_data.fence_val = priv->cmd->fence_val;

  GST_LOG_OBJECT (self, "Enqueue data %" G_GUINT64_FORMAT,
      priv->cmd->fence_val);

  GST_VIDEO_ENCODER_STREAM_UNLOCK (self);
  {
    std::lock_guard < std::mutex > lk (priv->session->queue_lock);
    gst_vec_deque_push_tail_struct (priv->session->output_queue, &output_data);
    priv->session->queue_cond.notify_one ();
  }
  GST_VIDEO_ENCODER_STREAM_LOCK (self);

  if (!priv->output_thread) {
    GST_DEBUG_OBJECT (self, "Spawning output thread");
    priv->output_thread = g_thread_new ("GstD3D12H264EncLoop",
        (GThreadFunc) gst_d3d12_encoder_output_loop, self);
  }

  return priv->last_flow;
}

/* Encode the reference frame first, then pending B-frames
 * in display order.
 *
 * Display order: I0 B1 B2 P3 B4 B5 P6
 * Encode order:  I0 P3 B1 B2 P6 B4 B5
 *
 * Only one frame of DTS offset is needed regardless of
 * the number of consecutive B-frames. */
static GstFlowReturn
gst_d3d12_encoder_encode_group (GstD3D12Encoder * self,
    const GstD3D12EncoderFrame * ref,
    D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAGS seq_flags,
    gboolean need_new_session, guint prev_max_subregions)
{
  auto priv = self->priv;
  auto frame = ref->frame;

  frame->dts = frame->pts;

  /* Keep the DTS offset stable across runtime GOP size changes. */
  if (priv->config.max_bframes) {
    if (GST_CLOCK_TIME_IS_VALID (priv->last_ref_pts)) {
      frame->dts = priv->last_ref_pts;
    } else if (GST_CLOCK_TIME_IS_VALID (frame->pts) &&
        frame->pts >= priv->frame_duration) {
      frame->dts = frame->pts - priv->frame_duration;
    }
  }
  priv->last_ref_pts = frame->pts;

  auto ret = gst_d3d12_encoder_encode_frame (self, ref, seq_flags,
      need_new_session, prev_max_subregions);
  /* *INDENT-OFF* */
  for (auto & b : priv->pending) {
    if (ret != GST_FLOW_OK) {
      gst_video_encoder_release_frame (GST_VIDEO_ENCODER (self), b.frame);
      continue;
    }

    b.frame->dts = b.frame->pts;
    ret = gst_d3d12_encoder_encode_frame (self, &b,
        D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE, FALSE,
        priv->config.max_subregions);
  }
  /* *INDENT-ON* */

  priv->pending.clear ();

  return ret;
}

static GstFlowReturn
gst_d3d12_encoder_finish_gop (GstD3D12Encoder * self)
{
  auto priv = self->priv;
  if (priv->pending.empty ())
    return GST_FLOW_OK;

  /* Close the GOP without referencing a picture across the boundary. */
  auto ref = priv->pending.back ();
  priv->pending.pop_back ();
  ref.type = GST_D3D12_ENCODER_FRAME_P;
  return gst_d3d12_encoder_encode_group (self, &ref,
      D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE, FALSE,
      priv->config.max_subregions);
}

static GstFlowReturn
gst_d3d12_encoder_handle_frame (GstVideoEncoder * encoder,
    GstVideoCodecFrame * frame)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;
  auto & config = priv->config;
  auto klass = GST_D3D12_ENCODER_GET_CLASS (self);

  if (!priv->session) {
    GST_ERROR_OBJECT (self, "Encoding session is not configured");
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  if (!priv->session->encoder || !priv->session->heap) {
    GST_ERROR_OBJECT (self, "Previous reconfigure failed");
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  if (priv->last_flow != GST_FLOW_OK) {
    GST_WARNING_OBJECT (self, "Last flow was %s",
        gst_flow_get_name (priv->last_flow));
    gst_video_encoder_release_frame (encoder, frame);
    return priv->last_flow;
  }

  if (GST_VIDEO_CODEC_FRAME_IS_FORCE_KEYFRAME (frame)) {
    auto ret = gst_d3d12_encoder_finish_gop (self);
    if (ret != GST_FLOW_OK) {
      gst_video_encoder_release_frame (encoder, frame);
      return ret;
    }
    priv->gop_position = 0;
  }

  auto prev_max_subregions = config.max_subregions;
  auto prev_bframes = priv->bframes;
  auto seq_flags = D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE;
  gboolean level_changed = FALSE;
  /* Defer reconfiguration until all pending B-frames are encoded.
   * Reconfiguration may reset the DPB and discard reference frames
   * needed by pending B-frames. */
  if (priv->pending.empty () &&
      !klass->reconfigure (self, priv->cmd->video_device.Get (), &config,
          &seq_flags, &level_changed)) {
    GST_ERROR_OBJECT (self, "Reconfigure failed");
    gst_video_encoder_release_frame (encoder, frame);
    return GST_FLOW_ERROR;
  }

  if (prev_bframes != priv->bframes) {
    auto latency = priv->bframes * priv->frame_duration;
    gst_video_encoder_set_latency (encoder, latency, latency);
  }

  gboolean need_new_session = level_changed ||
      gst_d3d12_encoder_check_needs_new_session (config.support_flags,
      seq_flags);
  if (need_new_session)
    priv->gop_position = 0;

  bool last_in_gop = priv->gop_size > 0 &&
      priv->gop_position + 1 == priv->gop_size;
  bool reconfigured =
      seq_flags != D3D12_VIDEO_ENCODER_SEQUENCE_CONTROL_FLAG_NONE;

  GstD3D12EncoderFrame enc_frame = { };
  enc_frame.frame = frame;
  enc_frame.display_order = priv->display_order++;
  if (priv->gop_position == 0) {
    GST_LOG_OBJECT (self, "Sync point at frame %" G_GUINT64_FORMAT,
        enc_frame.display_order);
    enc_frame.type = GST_D3D12_ENCODER_FRAME_IDR;
    GST_VIDEO_CODEC_FRAME_SET_SYNC_POINT (frame);
  } else if (priv->pending.size () < priv->bframes &&
      !last_in_gop && !reconfigured) {
    enc_frame.type = GST_D3D12_ENCODER_FRAME_B;
  } else {
    enc_frame.type = GST_D3D12_ENCODER_FRAME_P;
  }

  priv->gop_position++;
  if (priv->gop_size && priv->gop_position >= priv->gop_size)
    priv->gop_position = 0;

  if (enc_frame.type == GST_D3D12_ENCODER_FRAME_B) {
    priv->pending.push_back (enc_frame);
    return GST_FLOW_OK;
  }

  return gst_d3d12_encoder_encode_group (self, &enc_frame, seq_flags,
      need_new_session, prev_max_subregions);
}

static GstFlowReturn
gst_d3d12_encoder_finish (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);

  GST_DEBUG_OBJECT (self, "Finish");

  auto ret = gst_d3d12_encoder_finish_gop (self);
  gst_d3d12_encoder_drain (self, TRUE);

  return ret == GST_FLOW_OK ? self->priv->last_flow.load () : ret;
}

static gboolean
gst_d3d12_encoder_flush (GstVideoEncoder * encoder)
{
  auto self = GST_D3D12_ENCODER (encoder);
  auto priv = self->priv;

  GST_DEBUG_OBJECT (self, "Flush");

  priv->gop_position = 0;
  priv->last_ref_pts = GST_CLOCK_TIME_NONE;
  priv->flushing = true;
  gst_d3d12_encoder_drain (self, TRUE);
  priv->flushing = false;
  priv->last_flow = GST_FLOW_OK;

  return TRUE;
}

GType
gst_d3d12_encoder_rate_control_get_type (void)
{
  static GType type = 0;
  static const GEnumValue methods[] = {
    {D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CQP, "Constant QP", "cqp"},
    {D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR, "Constant bitrate", "cbr"},
    {D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_VBR, "Variable bitrate", "vbr"},
    {D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_QVBR,
        "Constant quality variable bitrate", "qvbr"},
    {0, nullptr, nullptr},
  };

  GST_D3D12_CALL_ONCE_BEGIN {
    type = g_enum_register_static ("GstD3D12EncoderRateControl", methods);
  } GST_D3D12_CALL_ONCE_END;

  return type;
}

GType
gst_d3d12_encoder_rate_control_support_get_type (void)
{
  static GType type = 0;
  static const GFlagsValue methods[] = {
    {(1 << D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CQP), "Constant QP", "cqp"},
    {(1 << D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_CBR), "Constant bitrate",
        "cbr"},
    {(1 << D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_VBR), "Variable bitrate",
        "vbr"},
    {(1 << D3D12_VIDEO_ENCODER_RATE_CONTROL_MODE_QVBR),
        "Constant quality variable bitrate", "qvbr"},
    {0, nullptr, nullptr},
  };

  GST_D3D12_CALL_ONCE_BEGIN {
    type = g_flags_register_static ("GstD3D12EncoderRateControlSupport",
        methods);
  } GST_D3D12_CALL_ONCE_END;

  return type;
}

GType
gst_d3d12_encoder_subregion_layout_get_type (void)
{
  static GType type = 0;
  static const GEnumValue methods[] = {
    {D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME,
        "Full frame without partitioning", "full"},
    {D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_BYTES_PER_SUBREGION,
        "Bytes per subregion", "bytes"},
    {D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_SQUARE_UNITS_PER_SUBREGION_ROW_UNALIGNED,
        "Coding units (e.g., macroblock) per subregion", "coding-units"},
    {D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_UNIFORM_PARTITIONING_ROWS_PER_SUBREGION,
        "Uniform rows per subregion", "rows"},
    {D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_UNIFORM_PARTITIONING_SUBREGIONS_PER_FRAME,
        "Uniform subregions per frame", "subregions"},
    {0, nullptr, nullptr},
  };

  GST_D3D12_CALL_ONCE_BEGIN {
    type = g_enum_register_static ("GstD3D12EncoderSubregionLayout", methods);
  } GST_D3D12_CALL_ONCE_END;

  return type;
}

GType
gst_d3d12_encoder_subregion_layout_support_get_type (void)
{
  static GType type = 0;
  static const GFlagsValue methods[] = {
    {(1 << D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_FULL_FRAME),
        "Full frame without partitioning", "full"},
    {(1 << D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_BYTES_PER_SUBREGION),
        "Bytes per subregion", "bytes"},
    {(1 << D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_SQUARE_UNITS_PER_SUBREGION_ROW_UNALIGNED),
        "Coding units (e.g., macroblock) per subregion", "coding-units"},
    {(1 << D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_UNIFORM_PARTITIONING_ROWS_PER_SUBREGION),
        "Uniform rows (in coding-unit) per subregion", "rows"},
    {(1 << D3D12_VIDEO_ENCODER_FRAME_SUBREGION_LAYOUT_MODE_UNIFORM_PARTITIONING_SUBREGIONS_PER_FRAME),
        "Uniform subregions per frame", "subregions"},
    {0, nullptr, nullptr},
  };

  GST_D3D12_CALL_ONCE_BEGIN {
    type = g_flags_register_static ("GstD3D12EncoderSubregionLayoutSupport",
        methods);
  } GST_D3D12_CALL_ONCE_END;

  return type;
}

GType
gst_d3d12_encoder_sei_insert_mode_get_type (void)
{
  static GType type = 0;
  static const GEnumValue modes[] = {
    {GST_D3D12_ENCODER_SEI_INSERT, "Insert", "insert"},
    {GST_D3D12_ENCODER_SEI_INSERT_AND_DROP, "Insert and drop",
        "insert-and-drop"},
    {GST_D3D12_ENCODER_SEI_DISABLED, "Disabled", "disabled"},
    {0, nullptr, nullptr}
  };

  GST_D3D12_CALL_ONCE_BEGIN {
    type = g_enum_register_static ("GstD3D12EncoderSeiInsertMode", modes);
  } GST_D3D12_CALL_ONCE_END;

  return type;
}

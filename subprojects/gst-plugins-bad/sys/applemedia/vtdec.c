/* GStreamer
 * Copyright (C) 2010, 2013 Ole André Vadla Ravnås <oleavr@soundrop.com>
 * Copyright (C) 2012-2016 Alessandro Decina <alessandro.d@gmail.com>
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
 * Free Software Foundation, Inc., 51 Franklin Street, Suite 500,
 * Boston, MA 02110-1335, USA.
 */
/**
 * SECTION:element-vtdec
 * @title: vtdec
 *
 * Apple VideoToolbox based decoder which might use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example launch line
 * |[
 * gst-launch-1.0 -v filesrc location=file.mov ! qtdemux ! queue ! h264parse ! vtdec ! videoconvert ! autovideosink
 * ]|
 * Decode h264 video from a mov file.
 *
 */

/**
 * SECTION:element-vtdec_hw
 * @title: vtdec_hw
 *
 * Apple VideoToolbox based HW-only decoder.
 *
 * ## Example launch line
 * |[
 * gst-launch-1.0 -v filesrc location=file.mov ! qtdemux ! queue ! h264parse ! vtdec_hw ! videoconvert ! autovideosink
 * ]|
 * Decode h264 video from a mov file.
 *
 */

/**
 * SECTION:element-vth264dec
 * @title: vth264dec
 *
 * Apple VideoToolbox H.264 decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vth264dec ! videoconvert ! autovideosink
 * ]| Decode H.264 video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vth264dec_hw
 * @title: vth264dec_hw
 *
 * Apple VideoToolbox H.264 HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vth264dec_hw ! videoconvert ! autovideosink
 * ]| Decode H.264 video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vth265dec
 * @title: vth265dec
 *
 * Apple VideoToolbox H.265 decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vth265dec ! videoconvert ! autovideosink
 * ]| Decode H.265 video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vth265dec_hw
 * @title: vth265dec_hw
 *
 * Apple VideoToolbox H.265 HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vth265dec_hw ! videoconvert ! autovideosink
 * ]| Decode H.265 video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtav1dec
 * @title: vtav1dec
 *
 * Apple VideoToolbox AV1 decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vtav1dec ! videoconvert ! autovideosink
 * ]| Decode AV1 video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtav1dec_hw
 * @title: vtav1dec_hw
 *
 * Apple VideoToolbox AV1 HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mp4 ! parsebin ! vtav1dec_hw ! videoconvert ! autovideosink
 * ]| Decode AV1 video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtmpeg2dec
 * @title: vtmpeg2dec
 *
 * Apple VideoToolbox MPEG-2 decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.ts ! parsebin ! vtmpeg2dec ! videoconvert ! autovideosink
 * ]| Decode MPEG-2 video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtmpeg2dec_hw
 * @title: vtmpeg2dec_hw
 *
 * Apple VideoToolbox MPEG-2 HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.ts ! parsebin ! vtmpeg2dec_hw ! videoconvert ! autovideosink
 * ]| Decode MPEG-2 video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtjpegdec
 * @title: vtjpegdec
 *
 * Apple VideoToolbox JPEG decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.avi ! parsebin ! vtjpegdec ! videoconvert ! autovideosink
 * ]| Decode Motion JPEG video from an AVI file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtjpegdec_hw
 * @title: vtjpegdec_hw
 *
 * Apple VideoToolbox JPEG HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.avi ! parsebin ! vtjpegdec_hw ! videoconvert ! autovideosink
 * ]| Decode Motion JPEG video from an AVI file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtproresdec
 * @title: vtproresdec
 *
 * Apple VideoToolbox ProRes decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mov ! parsebin ! vtproresdec ! videoconvert ! autovideosink
 * ]| Decode ProRes video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtproresdec_hw
 * @title: vtproresdec_hw
 *
 * Apple VideoToolbox ProRes HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.mov ! parsebin ! vtproresdec_hw ! videoconvert ! autovideosink
 * ]| Decode ProRes video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtvp9dec
 * @title: vtvp9dec
 *
 * Apple VideoToolbox VP9 decoder, which can either use a HW or a SW
 * implementation depending on the device.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.webm ! parsebin ! vtvp9dec ! videoconvert ! autovideosink
 * ]| Decode VP9 video from a file.
 *
 * Since: 1.30
 */

/**
 * SECTION:element-vtvp9dec_hw
 * @title: vtvp9dec_hw
 *
 * Apple VideoToolbox VP9 HW-only decoder.
 *
 * ## Example pipeline
 * |[
 * gst-launch-1.0 -v filesrc location=file.webm ! parsebin ! vtvp9dec_hw ! videoconvert ! autovideosink
 * ]| Decode VP9 video from a file using a hardware decoder.
 *
 * Since: 1.30
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>
#include <stddef.h>
#include <dlfcn.h>
#include "vtdec.h"
#include <gst/gst.h>
#include <gst/pbutils/codec-utils.h>
#include <gst/video/video.h>
#include <gst/video/gstvideodecoder.h>
#ifdef HAVE_GST_GL
#include <gst/gl/gstglcontext.h>
#endif
#include <gst/allocators/gstiosurface.h>
#include <gst/codecparsers/gstav1parser.h>
#include <gst/codecparsers/gsth264parser.h>
#include <gst/codecparsers/gsth265parser.h>

#include "vtutil.h"
#include "helpers.h"
#include "corevideobuffer.h"
#include "coremediabuffer.h"
#ifdef HAVE_GST_GL
#include "videotexturecache-gl.h"
#endif

#ifdef APPLEMEDIA_MOLTENVK
#include <MoltenVK/mvk_private_api.h>
#include "videotexturecache-vulkan.h"
#endif

GST_DEBUG_CATEGORY_STATIC (gst_vtdec_debug_category);
#define GST_CAT_DEFAULT gst_vtdec_debug_category

/* Added in Xcode 13 */
#if MAC_OS_X_VERSION_MAX_ALLOWED < 120000
#define kVTVideoDecoderReferenceMissingErr -17694
#endif

#ifdef APPLEMEDIA_MOLTENVK
/* Temporary MoltenVK-specific warning probe for issue #2705.
 * Remove this once GStreamer ships a MoltenVK version containing the fix:
 * https://github.com/KhronosGroup/MoltenVK/issues/2705
 */
static gboolean
gst_vtdec_moltenvk_argument_buffers_enabled (GstVtdec * vtdec)
{
  static const size_t arg_buffers_field_end = offsetof (MVKConfiguration,
      useMetalArgumentBuffers) + sizeof (VkBool32);
  PFN_vkGetMoltenVKConfigurationMVK get_mvk_config;
  MVKConfiguration config;
  size_t config_size = sizeof (config);
  VkResult result;

  get_mvk_config =
      (PFN_vkGetMoltenVKConfigurationMVK) dlsym (RTLD_DEFAULT,
      "vkGetMoltenVKConfigurationMVK");
  if (!get_mvk_config) {
    get_mvk_config = (PFN_vkGetMoltenVKConfigurationMVK)
        gst_vulkan_instance_get_proc_address (vtdec->instance,
        "vkGetMoltenVKConfigurationMVK");
  }
  if (!get_mvk_config) {
    GST_WARNING_OBJECT (vtdec,
        "MoltenVK config probe could not resolve vkGetMoltenVKConfigurationMVK");
    return FALSE;
  }

  memset (&config, 0, sizeof (config));
  result = get_mvk_config (VK_NULL_HANDLE, &config, &config_size);
  if (result != VK_SUCCESS && result != VK_INCOMPLETE) {
    GST_WARNING_OBJECT (vtdec,
        "MoltenVK configuration query failed with VkResult %d", result);
    return FALSE;
  }

  if (config_size < arg_buffers_field_end) {
    GST_WARNING_OBJECT (vtdec,
        "MoltenVK configuration size %zu does not cover useMetalArgumentBuffers",
        config_size);
    return FALSE;
  }

  return config.useMetalArgumentBuffers != VK_FALSE;
}

static void
gst_vtdec_warn_moltenvk_argument_buffers (GstVtdec * vtdec)
{
  static gsize warned_once = 0;
  static const gchar *message =
      "vtdec Vulkan output on MoltenVK may lose the device when Metal "
      "argument buffers are enabled; workaround: "
      "MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS=0; upstream: "
      "https://github.com/KhronosGroup/MoltenVK/issues/2705.";

  if (!gst_vtdec_moltenvk_argument_buffers_enabled (vtdec))
    return;

  if (!g_once_init_enter (&warned_once))
    return;

  GST_ELEMENT_WARNING (vtdec, RESOURCE, FAILED, ("%s", message), (NULL));

  g_once_init_leave (&warned_once, 1);
}
#endif

typedef enum
{
  NoneSupported = 0,
  Av1Supported = 1 << 0,
  Vp9Supported = 1 << 1,
} SupplementalSupport;

enum
{
  /* leave some headroom for new GstVideoCodecFrameFlags flags */
  VTDEC_FRAME_FLAG_SKIP = (1 << 10),
  VTDEC_FRAME_FLAG_DROP = (1 << 11),
  VTDEC_FRAME_FLAG_ERROR = (1 << 12),
};

#define GST_VTDEC_CODEC_TYPE_IS_PRORES(codec) \
    ((codec) == kCMVideoCodecType_AppleProRes422 \
    || (codec) == kCMVideoCodecType_AppleProRes4444XQ \
    || (codec) == kCMVideoCodecType_AppleProRes4444 \
    || (codec) == kCMVideoCodecType_AppleProRes422HQ \
    || (codec) == kCMVideoCodecType_AppleProRes422LT \
    || (codec) == kCMVideoCodecType_AppleProRes422Proxy)

#if TARGET_OS_OSX || TARGET_OS_VISION || TARGET_OS_IOS || TARGET_OS_TV
#define GST_VTDEC_HAVE_HW_DECODER_SPEC 1
#if MAC_OS_X_VERSION_MAX_ALLOWED < 140000
#define GST_VTDEC_HW_DECODER_SPEC_AVAILABLE() \
    __builtin_available (macOS 10.9, iOS 17.0, tvOS 17.0, *)
#else
#define GST_VTDEC_HW_DECODER_SPEC_AVAILABLE() \
    __builtin_available (macOS 10.9, iOS 17.0, tvOS 17.0, visionOS 1.0, *)
#endif
#else
#define GST_VTDEC_HAVE_HW_DECODER_SPEC 0
#define GST_VTDEC_HW_DECODER_SPEC_AVAILABLE() FALSE
#endif

static void gst_vtdec_finalize (GObject * object);

static gboolean gst_vtdec_start (GstVideoDecoder * decoder);
static gboolean gst_vtdec_stop (GstVideoDecoder * decoder);
static void gst_vtdec_output_loop (GstVtdec * self);
static gboolean gst_vtdec_negotiate (GstVideoDecoder * decoder);
static gboolean gst_vtdec_set_format (GstVideoDecoder * decoder,
    GstVideoCodecState * state);
static gboolean gst_vtdec_flush (GstVideoDecoder * decoder);
static GstFlowReturn gst_vtdec_finish (GstVideoDecoder * decoder);
static GstFlowReturn gst_vtdec_drain (GstVideoDecoder * decoder);
static gboolean gst_vtdec_sink_event (GstVideoDecoder * decoder,
    GstEvent * event);
static GstStateChangeReturn gst_vtdec_change_state (GstElement * element,
    GstStateChange transition);
static GstFlowReturn gst_vtdec_handle_frame (GstVideoDecoder * decoder,
    GstVideoCodecFrame * frame);

static OSStatus gst_vtdec_create_session (GstVtdec * vtdec,
    GstVideoFormat format, gboolean enable_hardware);
static void gst_vtdec_invalidate_session (GstVtdec * vtdec);
static CMSampleBufferRef cm_sample_buffer_from_gst_buffer (GstVtdec * vtdec,
    GstBuffer * buf);
static GstFlowReturn gst_vtdec_drain_decoder (GstVideoDecoder * decoder,
    gboolean flush);
static CMFormatDescriptionRef create_format_description (GstVtdec * vtdec,
    CMVideoCodecType cm_format);
static CMFormatDescriptionRef
create_format_description_from_codec_data (GstVtdec * vtdec,
    CMVideoCodecType cm_format, GstBuffer * codec_data);
static void gst_vtdec_session_output_callback (void
    *decompression_output_ref_con, void *source_frame_ref_con, OSStatus status,
    VTDecodeInfoFlags info_flags, CVImageBufferRef image_buffer, CMTime pts,
    CMTime duration);
static gboolean compute_h264_reorder_queue_size (GstVtdec * vtdec,
    GstBuffer * codec_data, int *length);
static gboolean compute_hevc_reorder_queue_size (GstVtdec * vtdec,
    GstBuffer * codec_data, int *length);
static gboolean gst_vtdec_hevc_codec_data_has_alpha (GstVtdec * vtdec,
    GstBuffer * codec_data);
static gboolean gst_vtdec_compute_reorder_queue_size (GstVtdec * vtdec,
    CMVideoCodecType cm_format, GstBuffer * codec_data,
    int *reorder_queue_size);
static gboolean gst_vtdec_check_vp9_support (GstVtdec * vtdec);
static gboolean gst_vtdec_build_vp9_vpcc_from_caps (GstVtdec * vtdec,
    GstCaps * caps);
static gboolean gst_vtdec_check_av1_support (GstVtdec * vtdec);
static gboolean gst_vtdec_handle_av1_sequence_header (GstVtdec * vtdec,
    GstVideoCodecFrame * frame);
static gboolean gst_vtdec_av1_codec_data_has_obu (GstBuffer * codec_data);
static gboolean gst_vtdec_av1_config_record_has_seq_hdr_obu
    (const GstAV1DecoderConfigRecord * config);
static void gst_vtdec_set_latency (GstVtdec * vtdec);
static void gst_vtdec_set_context (GstElement * element, GstContext * context);
static GstCaps *gst_vtdec_getcaps (GstVideoDecoder * decoder, GstCaps * filter);
static gboolean gst_vtdec_sink_query (GstVideoDecoder * decoder,
    GstQuery * query);

#define VTDEC_CM_FORMAT_NONE ((CMVideoCodecType) 0)

#define VTDEC_H264_SINK_CAPS \
    "video/x-h264, stream-format=avc, alignment=au," \
    " width=(int)[8, MAX], height=(int)[8, MAX]"
#define VTDEC_H265_SINK_CAPS \
    "video/x-h265, stream-format=(string){ hev1, hvc1 }, alignment=au," \
    " width=(int)[16, MAX], height=(int)[16, MAX]"
#define VTDEC_AV1_SINK_CAPS \
    "video/x-av1, stream-format=obu-stream, alignment=(string){ tu, frame }, " \
    "width=(int)[64, MAX], height=(int)[64, MAX]"
#define VTDEC_MPEG2_SINK_CAPS \
    "video/mpeg, mpegversion=2, systemstream=false, parsed=true"
#define VTDEC_JPEG_SINK_CAPS "image/jpeg, sof-marker=(int){ 0, 1, 2 }"
#define VTDEC_JPEG_HW_SINK_CAPS "image/jpeg, sof-marker=(int)0"
#define VTDEC_PRORES_SINK_CAPS \
    "video/x-prores, variant = { (string)standard, (string)hq, (string)lt," \
    " (string)proxy, (string)4444, (string)4444xq }"
#define VTDEC_VP9_SINK_CAPS \
    "video/x-vp9, profile=(string){ 0, 2 }, " \
    " width=(int)[64, MAX], height=(int)[64, MAX]"
#define VTDEC_LEGACY_SINK_CAPS(jpeg_caps) \
    VTDEC_H264_SINK_CAPS ";" \
    VTDEC_H265_SINK_CAPS ";" \
    VTDEC_AV1_SINK_CAPS ";" \
    VTDEC_MPEG2_SINK_CAPS ";" \
    jpeg_caps ";" \
    VTDEC_PRORES_SINK_CAPS ";" \
    VTDEC_VP9_SINK_CAPS

#define VTDEC_SINK_TEMPLATE(codec, caps) \
static GstStaticPadTemplate G_PASTE (G_PASTE (gst_vtdec_, codec), \
    _sink_template) = \
    GST_STATIC_PAD_TEMPLATE ("sink", GST_PAD_SINK, GST_PAD_ALWAYS, \
    GST_STATIC_CAPS (caps))

VTDEC_SINK_TEMPLATE (h264, VTDEC_H264_SINK_CAPS);
VTDEC_SINK_TEMPLATE (h265, VTDEC_H265_SINK_CAPS);
VTDEC_SINK_TEMPLATE (av1, VTDEC_AV1_SINK_CAPS);
VTDEC_SINK_TEMPLATE (mpeg2, VTDEC_MPEG2_SINK_CAPS);
VTDEC_SINK_TEMPLATE (jpeg, VTDEC_JPEG_SINK_CAPS);
VTDEC_SINK_TEMPLATE (jpeg_hw, VTDEC_JPEG_HW_SINK_CAPS);
VTDEC_SINK_TEMPLATE (prores, VTDEC_PRORES_SINK_CAPS);
VTDEC_SINK_TEMPLATE (vp9, VTDEC_VP9_SINK_CAPS);
VTDEC_SINK_TEMPLATE (legacy, VTDEC_LEGACY_SINK_CAPS (VTDEC_JPEG_SINK_CAPS));
VTDEC_SINK_TEMPLATE (legacy_hw,
    VTDEC_LEGACY_SINK_CAPS (VTDEC_JPEG_HW_SINK_CAPS));

static SupplementalSupport gst_vtdec_codec_support = NoneSupported;

#define VIDEO_SRC_CAPS_NATIVE_FORMATS "{ NV12, AYUV64, ARGB64_BE, P010_10LE, AV12, BGRA, ARGB }"

/* TODO: Add support for more formats to videotexturecache-vulkan/gl.
 * VideoToolbox will output most formats with HW-backed buffers,
 * but our GL/Vulkan code does not support handling them yet. */
#define VIDEO_SRC_CAPS_GL_FORMATS "{ NV12 }"
#define VIDEO_SRC_CAPS_VULKAN_FORMATS "{ NV12, BGRA }"

#ifdef HAVE_GST_GL
#define VIDEO_SRC_CAPS_GL                                               \
    GST_VIDEO_CAPS_MAKE_WITH_FEATURES(GST_CAPS_FEATURE_MEMORY_GL_MEMORY,\
        VIDEO_SRC_CAPS_GL_FORMATS) ", "                                 \
    "texture-target = (string) rectangle ;"
#else
#define VIDEO_SRC_CAPS_GL
#endif

#define VIDEO_SRC_CAPS_NATIVE                                           \
    VIDEO_SRC_CAPS_GL                                                   \
    GST_VIDEO_CAPS_MAKE(VIDEO_SRC_CAPS_NATIVE_FORMATS) ";"              \
    GST_VIDEO_CAPS_MAKE_WITH_FEATURES(GST_CAPS_FEATURE_MEMORY_IOSURFACE,\
        VIDEO_SRC_CAPS_NATIVE_FORMATS)

#ifdef APPLEMEDIA_MOLTENVK
#define VIDEO_SRC_CAPS                                                      \
    GST_VIDEO_CAPS_MAKE_WITH_FEATURES(GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE, \
        VIDEO_SRC_CAPS_VULKAN_FORMATS) ";" VIDEO_SRC_CAPS_NATIVE
#else
#define VIDEO_SRC_CAPS VIDEO_SRC_CAPS_NATIVE
#endif

G_DEFINE_TYPE (GstVtdec, gst_vtdec, GST_TYPE_VIDEO_DECODER);

static void
gst_vtdec_configure_subclass (GstVtdecClass * klass,
    GstStaticPadTemplate * sink_template, CMVideoCodecType cm_format,
    const gchar * longname)
{
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);

  g_return_if_fail (sink_template != NULL);

  gst_element_class_add_static_pad_template (element_class, sink_template);

  gst_element_class_set_static_metadata (element_class, longname,
      "Codec/Decoder/Video/Hardware", "Apple VideoToolbox Decoder",
      "Ole André Vadla Ravnås <oleavr@soundrop.com>; "
      "Alessandro Decina <alessandro.d@gmail.com>");

  klass->cm_format = cm_format;
  klass->require_hardware = FALSE;
}

static void
gst_vtdec_configure_inherited_subclass (GstVtdecClass * klass,
    CMVideoCodecType cm_format, const gchar * longname)
{
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);

  if (cm_format == kCMVideoCodecType_JPEG)
    gst_element_class_add_static_pad_template (element_class,
        &gst_vtdec_jpeg_hw_sink_template);
  else if (cm_format == VTDEC_CM_FORMAT_NONE)
    gst_element_class_add_static_pad_template (element_class,
        &gst_vtdec_legacy_hw_sink_template);

  gst_element_class_set_static_metadata (element_class, longname,
      "Codec/Decoder/Video/Hardware", "Apple VideoToolbox Decoder",
      "Ole André Vadla Ravnås <oleavr@soundrop.com>; "
      "Alessandro Decina <alessandro.d@gmail.com>");

  klass->cm_format = cm_format;
  klass->require_hardware = TRUE;
}

static void
gst_vtdec_class_init (GstVtdecClass * klass)
{
  GObjectClass *gobject_class = G_OBJECT_CLASS (klass);
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
  GstVideoDecoderClass *video_decoder_class = GST_VIDEO_DECODER_CLASS (klass);

  {
    GstCaps *caps = gst_caps_from_string (VIDEO_SRC_CAPS);
    /* RGBA64_LE is kCVPixelFormatType_64RGBALE, only available on macOS 11.3+ */
    if (GST_APPLEMEDIA_HAVE_64RGBALE) {
      caps = gst_vtutil_caps_append_video_format (caps, "RGBA64_LE",
          GST_CAPS_FEATURE_MEMORY_SYSTEM_MEMORY);
      caps = gst_vtutil_caps_append_video_format (caps, "RGBA64_LE",
          GST_CAPS_FEATURE_MEMORY_IOSURFACE);
    }
    gst_element_class_add_pad_template (element_class,
        gst_pad_template_new ("src", GST_PAD_SRC, GST_PAD_ALWAYS, caps));
    gst_caps_unref (caps);
  }

  gobject_class->finalize = gst_vtdec_finalize;
  element_class->set_context = gst_vtdec_set_context;
  element_class->change_state = gst_vtdec_change_state;
  video_decoder_class->start = GST_DEBUG_FUNCPTR (gst_vtdec_start);
  video_decoder_class->stop = GST_DEBUG_FUNCPTR (gst_vtdec_stop);
  video_decoder_class->negotiate = GST_DEBUG_FUNCPTR (gst_vtdec_negotiate);
  video_decoder_class->set_format = GST_DEBUG_FUNCPTR (gst_vtdec_set_format);
  video_decoder_class->flush = GST_DEBUG_FUNCPTR (gst_vtdec_flush);
  video_decoder_class->finish = GST_DEBUG_FUNCPTR (gst_vtdec_finish);
  video_decoder_class->drain = GST_DEBUG_FUNCPTR (gst_vtdec_drain);
  video_decoder_class->handle_frame =
      GST_DEBUG_FUNCPTR (gst_vtdec_handle_frame);
  video_decoder_class->sink_event = GST_DEBUG_FUNCPTR (gst_vtdec_sink_event);
  video_decoder_class->sink_query = GST_DEBUG_FUNCPTR (gst_vtdec_sink_query);
  video_decoder_class->getcaps = GST_DEBUG_FUNCPTR (gst_vtdec_getcaps);
}

static void
gst_vtdec_init (GstVtdec * vtdec)
{
  g_mutex_init (&vtdec->queue_mutex);
  g_cond_init (&vtdec->queue_cond);
  vtdec->cm_format = GST_VTDEC_GET_CLASS (vtdec)->cm_format;
  GST_PAD_SET_ACCEPT_INTERSECT (GST_VIDEO_DECODER_SINK_PAD (vtdec));
}

void
gst_vtdec_finalize (GObject * object)
{
  GstVtdec *vtdec = GST_VTDEC (object);

  GST_DEBUG_OBJECT (vtdec, "finalize");

  g_mutex_clear (&vtdec->queue_mutex);
  g_cond_clear (&vtdec->queue_cond);

  G_OBJECT_CLASS (gst_vtdec_parent_class)->finalize (object);
}

static gboolean
gst_vtdec_start (GstVideoDecoder * decoder)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);

  GST_DEBUG_OBJECT (vtdec, "start");

  vtdec->is_flushing = FALSE;
  vtdec->is_draining = FALSE;
  vtdec->downstream_ret = GST_FLOW_OK;
  g_atomic_int_set (&vtdec->require_reset, FALSE);
  vtdec->reorder_queue = gst_vec_deque_new (0);

  /* Create the output task, but pause it immediately */
  vtdec->pause_task = TRUE;
  if (!gst_pad_start_task (GST_VIDEO_DECODER_SRC_PAD (decoder),
          (GstTaskFunction) gst_vtdec_output_loop, gst_object_ref (vtdec),
          gst_object_unref)) {
    GST_ERROR_OBJECT (vtdec, "failed to start output thread");
    return FALSE;
  }
  /* This blocks until the loop actually pauses */
  gst_pad_pause_task (GST_VIDEO_DECODER_SRC_PAD (decoder));
  vtdec->pause_task = FALSE;

#ifdef HAVE_GST_GL
  if (!vtdec->ctxh)
    vtdec->ctxh = gst_gl_context_helper_new (GST_ELEMENT (decoder));
#endif

  return TRUE;
}

static gboolean
gst_vtdec_stop (GstVideoDecoder * decoder)
{
  GstVideoCodecFrame *frame;
  GstVtdec *vtdec = GST_VTDEC (decoder);

  GST_DEBUG_OBJECT (vtdec, "stop");

  GST_VIDEO_DECODER_STREAM_LOCK (vtdec);
  gst_vtdec_drain_decoder (GST_VIDEO_DECODER_CAST (vtdec), TRUE);
  vtdec->downstream_ret = GST_FLOW_FLUSHING;
  GST_VIDEO_DECODER_STREAM_UNLOCK (vtdec);

  gst_pad_stop_task (GST_VIDEO_DECODER_SRC_PAD (decoder));

  while ((frame = gst_vec_deque_pop_head (vtdec->reorder_queue))) {
    gst_video_decoder_release_frame (decoder, frame);
  }
  gst_vec_deque_free (vtdec->reorder_queue);
  vtdec->reorder_queue = NULL;

  if (vtdec->input_state)
    gst_video_codec_state_unref (vtdec->input_state);
  vtdec->input_state = NULL;

  if (vtdec->session)
    gst_vtdec_invalidate_session (vtdec);

  if (vtdec->texture_cache)
    g_object_unref (vtdec->texture_cache);
  vtdec->texture_cache = NULL;

#ifdef HAVE_GST_GL
  if (vtdec->ctxh)
    gst_gl_context_helper_free (vtdec->ctxh);
  vtdec->ctxh = NULL;
#endif

  if (vtdec->format_description)
    CFRelease (vtdec->format_description);
  vtdec->format_description = NULL;

  if (vtdec->vp9_vpcc)
    gst_buffer_unref (vtdec->vp9_vpcc);
  vtdec->vp9_vpcc = NULL;

  if (vtdec->av1_sequence_header_obu)
    gst_buffer_unref (vtdec->av1_sequence_header_obu);
  vtdec->av1_sequence_header_obu = NULL;

#ifdef APPLEMEDIA_MOLTENVK
  gst_clear_object (&vtdec->device);
  gst_clear_object (&vtdec->instance);
#endif

  return TRUE;
}

static void
gst_vtdec_output_loop (GstVtdec * vtdec)
{
  GstVideoCodecFrame *frame;
  GstFlowReturn ret = GST_FLOW_OK;
  GstVideoDecoder *decoder = GST_VIDEO_DECODER (vtdec);

  g_mutex_lock (&vtdec->queue_mutex);
  while (gst_vec_deque_get_length (vtdec->reorder_queue) <=
      vtdec->reorder_queue_size && !vtdec->pause_task && !vtdec->is_flushing
      && !vtdec->is_draining) {
    g_cond_wait (&vtdec->queue_cond, &vtdec->queue_mutex);
  }

  /* If we're currently draining/flushing,
   * make sure to not pause before we output all the frames */
  if (vtdec->pause_task &&
      ((!vtdec->is_flushing && !vtdec->is_draining) ||
          gst_vec_deque_is_empty (vtdec->reorder_queue))) {
    GST_DEBUG_OBJECT (vtdec, "pausing output loop as requested");
    g_mutex_unlock (&vtdec->queue_mutex);
    gst_pad_pause_task (GST_VIDEO_DECODER_SRC_PAD (decoder));
    return;
  }

  /* push a buffer if there are enough frames to guarantee
   * that we push in PTS order, or if we're draining/flushing */
  while ((gst_vec_deque_get_length (vtdec->reorder_queue) >
          vtdec->reorder_queue_size) || vtdec->is_flushing
      || vtdec->is_draining) {
    gboolean is_flushing = vtdec->is_flushing;

    frame = gst_vec_deque_pop_head (vtdec->reorder_queue);
    g_cond_signal (&vtdec->queue_cond);
    g_mutex_unlock (&vtdec->queue_mutex);

    /* we need to check this in case reorder_queue_size=0 (jpeg for
     * example) or we're draining/flushing */
    if (frame) {
      if (frame->flags & VTDEC_FRAME_FLAG_ERROR) {
        GST_VIDEO_DECODER_ERROR (vtdec, 1, STREAM, DECODE,
            ("Got frame %d with an error flag", frame->system_frame_number),
            (NULL), ret);
        gst_video_decoder_release_frame (decoder, frame);
      } else if (is_flushing || (frame->flags & VTDEC_FRAME_FLAG_SKIP)) {
        GST_LOG_OBJECT (vtdec, "flushing frame %d", frame->system_frame_number);
        gst_video_decoder_release_frame (decoder, frame);
      } else if (frame->flags & VTDEC_FRAME_FLAG_DROP) {
        GST_LOG_OBJECT (vtdec, "dropping frame %d", frame->system_frame_number);
        gst_video_decoder_drop_frame (decoder, frame);
      } else {
        guint32 frame_num = frame->system_frame_number;
        GST_TRACE_OBJECT (vtdec, "pushing frame %d", frame_num);
        ret = gst_video_decoder_finish_frame (decoder, frame);
        GST_TRACE_OBJECT (vtdec, "frame %d push ret %s", frame_num,
            gst_flow_get_name (ret));
      }
    }

    g_mutex_lock (&vtdec->queue_mutex);
    if (!frame || ret != GST_FLOW_OK)
      break;
  }

  g_mutex_unlock (&vtdec->queue_mutex);
  GST_VIDEO_DECODER_STREAM_LOCK (vtdec);

  if (ret != GST_FLOW_OK) {
    g_mutex_lock (&vtdec->queue_mutex);

    /* Don't consider the FLUSHING ret an error if
     * something flagged is_flushing in the meantime */
    if (vtdec->is_flushing && ret == GST_FLOW_FLUSHING) {
      ret = GST_FLOW_OK;
    }

    /* Make sure handle_frame() won't get stuck due to the queue size limit */
    if (!vtdec->is_flushing) {
      GST_DEBUG_OBJECT (vtdec, "setting flushing flag");
      vtdec->is_flushing = TRUE;
      g_cond_signal (&vtdec->queue_cond);
    }

    g_mutex_unlock (&vtdec->queue_mutex);
  }

  vtdec->downstream_ret = ret;
  GST_VIDEO_DECODER_STREAM_UNLOCK (vtdec);

  if (ret != GST_FLOW_OK) {
    GST_DEBUG_OBJECT (vtdec, "pausing output task because of downstream: %s",
        gst_flow_get_name (ret));
    gst_pad_pause_task (GST_VIDEO_DECODER_SRC_PAD (decoder));
  }
}

static gboolean
gst_vtdec_ensure_output_loop (GstVtdec * vtdec)
{
  GstPad *pad = GST_VIDEO_DECODER_SRC_PAD (vtdec);
  GstTask *task = GST_PAD_TASK (pad);

  return gst_task_resume (task);
}

static void
gst_vtdec_pause_output_loop (GstVtdec * vtdec)
{
  g_mutex_lock (&vtdec->queue_mutex);
  vtdec->pause_task = TRUE;
  g_cond_signal (&vtdec->queue_cond);
  g_mutex_unlock (&vtdec->queue_mutex);

  gst_pad_pause_task (GST_VIDEO_DECODER_SRC_PAD (vtdec));
  GST_DEBUG_OBJECT (vtdec, "paused output thread");

  g_mutex_lock (&vtdec->queue_mutex);
  vtdec->pause_task = FALSE;
  g_mutex_unlock (&vtdec->queue_mutex);
}

#if defined(HAVE_GST_GL) || defined(APPLEMEDIA_MOLTENVK)
static void
setup_texture_cache (GstVtdec * vtdec, GstVideoFormat format)
{
  GstVideoCodecState *output_state;

  GST_INFO_OBJECT (vtdec, "setting up texture cache");
  output_state = gst_video_decoder_get_output_state (GST_VIDEO_DECODER (vtdec));
  gst_video_texture_cache_set_format (vtdec->texture_cache, format,
      output_state->caps);
  gst_video_codec_state_unref (output_state);
}
#endif

/*
 * Unconditionally output a high bit-depth + alpha format when decoding Apple
 * ProRes video if downstream supports it.
 * Also prefer alpha formats if we're decoding HEVC with alpha.
 * TODO: read src_pix_fmt to get the preferred output format
 * https://wiki.multimedia.cx/index.php/Apple_ProRes#Frame_header
 */
static GstVideoFormat
get_preferred_video_format (GstStructure * s, gboolean prores,
    gboolean hevc_alpha)
{
  const GValue *list = gst_structure_get_value (s, "format");
  guint i, size = gst_value_list_get_size (list);

  for (i = 0; i < size; i++) {
    const GValue *value = gst_value_list_get_value (list, i);
    const char *fmt = g_value_get_string (value);
    GstVideoFormat vfmt = gst_video_format_from_string (fmt);
    switch (vfmt) {
      case GST_VIDEO_FORMAT_NV12:
      case GST_VIDEO_FORMAT_P010_10LE:
        if (!prores && !hevc_alpha)
          return vfmt;
        break;
      case GST_VIDEO_FORMAT_AV12:
      case GST_VIDEO_FORMAT_BGRA:
      case GST_VIDEO_FORMAT_ARGB:
        if (hevc_alpha)
          return vfmt;
        break;
      case GST_VIDEO_FORMAT_AYUV64:
      case GST_VIDEO_FORMAT_ARGB64_BE:
        if (prores)
          return vfmt;
        break;
      case GST_VIDEO_FORMAT_RGBA64_LE:
        if (GST_APPLEMEDIA_HAVE_64RGBALE) {
          if (prores)
            return vfmt;
        } else {
          /* Codepath will never be hit on macOS older than Big Sur (11.3) */
          g_warn_if_reached ();
        }
        break;
      default:
        break;
    }
  }
  return GST_VIDEO_FORMAT_UNKNOWN;
}

static gboolean
gst_vtdec_needs_new_session (GstCaps * old_caps, GstCaps * new_caps)
{
  GstCaps *old_copy, *new_copy;
  gboolean ret;

  if (!old_caps)
    return TRUE;

  if (!new_caps)
    return FALSE;

  old_copy = gst_caps_copy (old_caps);
  new_copy = gst_caps_copy (new_caps);

  /* Just ignore the framerate for now, was causing decoding errors with some fmp4 files */
  gst_structure_remove_field (gst_caps_get_structure (old_copy, 0),
      "framerate");
  gst_structure_remove_field (gst_caps_get_structure (new_copy, 0),
      "framerate");

  ret = !gst_caps_is_equal (old_copy, new_copy);

  gst_caps_unref (old_copy);
  gst_caps_unref (new_copy);

  return ret;
}

static gboolean
gst_vtdec_negotiate (GstVideoDecoder * decoder)
{
  GstVideoCodecState *output_state = NULL;
  GstCaps *peercaps = NULL, *caps = NULL, *templcaps = NULL, *prevcaps = NULL;
  GstVideoFormat format = GST_VIDEO_FORMAT_UNKNOWN;
  GstVtdec *vtdec;
  OSStatus err = noErr;
  GstCapsFeatures *features = NULL;
#ifdef HAVE_GST_GL
  gboolean output_textures = FALSE;
#endif
#ifdef APPLEMEDIA_MOLTENVK
  gboolean output_vulkan = FALSE;
#endif

  GST_DEBUG_OBJECT (decoder, "negotiating");

  vtdec = GST_VTDEC (decoder);
  if (vtdec->session)
    gst_vtdec_drain_decoder (GST_VIDEO_DECODER_CAST (vtdec), FALSE);

  output_state = gst_video_decoder_get_output_state (GST_VIDEO_DECODER (vtdec));
  if (output_state) {
    prevcaps = gst_caps_ref (output_state->caps);
    gst_video_codec_state_unref (output_state);
  }

  templcaps =
      gst_pad_get_pad_template_caps (GST_VIDEO_DECODER_SRC_PAD (decoder));
  peercaps =
      gst_pad_peer_query_caps (GST_VIDEO_DECODER_SRC_PAD (vtdec), templcaps);
  gst_caps_unref (templcaps);
  if (gst_caps_is_empty (peercaps)) {
    GST_INFO_OBJECT (vtdec, "empty peer caps, can't negotiate");

    gst_caps_unref (peercaps);
    if (prevcaps)
      gst_caps_unref (prevcaps);

    return FALSE;
  }

  if (prevcaps && gst_caps_can_intersect (prevcaps, peercaps)) {
    /* The hardware decoder can become (temporarily) unavailable across
     * VTDecompressionSessionCreate/Destroy calls. So if the currently configured
     * caps are still accepted by downstream we keep them so we don't have to
     * destroy and recreate the session.
     */
    GST_INFO_OBJECT (vtdec,
        "current and peer caps are compatible, keeping current caps");
    caps = gst_caps_ref (prevcaps);
    gst_caps_unref (peercaps);
  } else {
    caps = peercaps;
  }

  caps = gst_caps_truncate (gst_caps_make_writable (caps));

  /* Try to use whatever video format downstream prefers */
  {
    GstStructure *s = gst_caps_get_structure (caps, 0);

    if (gst_structure_has_field_typed (s, "format", GST_TYPE_LIST)) {
      CMVideoCodecType codec =
          CMVideoFormatDescriptionGetCodecType (vtdec->format_description);
      format = get_preferred_video_format (s,
          GST_VTDEC_CODEC_TYPE_IS_PRORES (codec),
          codec == kCMVideoCodecType_HEVCWithAlpha);
    }

    if (format == GST_VIDEO_FORMAT_UNKNOWN) {
      const char *fmt;
      gst_structure_fixate_field (s, "format");
      fmt = gst_structure_get_string (s, "format");
      if (fmt)
        format = gst_video_format_from_string (fmt);
      else
        /* If all fails, just use NV12 */
        format = GST_VIDEO_FORMAT_NV12;
    }
  }

  features = gst_caps_get_features (caps, 0);
  if (features)
    features = gst_caps_features_copy (features);

  output_state = gst_video_decoder_set_output_state (GST_VIDEO_DECODER (vtdec),
      format, vtdec->video_info.width, vtdec->video_info.height,
      vtdec->input_state);
  if (vtdec->cm_format == kCMVideoCodecType_JPEG &&
      format == GST_VIDEO_FORMAT_NV12) {
    /* Request full-range NV12 below to retain JPEG's coded sample range and
     * centered chroma, without an intermediate video-range conversion. */
    output_state->info.colorimetry.range = GST_VIDEO_COLOR_RANGE_0_255;
    output_state->info.chroma_site = GST_VIDEO_CHROMA_SITE_NONE;
    if (output_state->info.colorimetry.matrix == GST_VIDEO_COLOR_MATRIX_UNKNOWN)
      output_state->info.colorimetry.matrix = GST_VIDEO_COLOR_MATRIX_BT601;
  }
  output_state->caps = gst_video_info_to_caps (&output_state->info);
  if (features) {
    gst_caps_set_features (output_state->caps, 0, features);

#if defined(HAVE_GST_GL) && (TARGET_OS_OSX || TARGET_OS_IOS || TARGET_OS_TV)
    output_textures =
        gst_caps_features_contains (features,
        GST_CAPS_FEATURE_MEMORY_GL_MEMORY);
    if (output_textures)
      gst_caps_set_simple (output_state->caps, "texture-target", G_TYPE_STRING,
#if TARGET_OS_OSX
          GST_GL_TEXTURE_TARGET_RECTANGLE_STR,
#else
          GST_GL_TEXTURE_TARGET_2D_STR,
#endif
          NULL);
#endif

#ifdef APPLEMEDIA_MOLTENVK
    output_vulkan =
        gst_caps_features_contains (features,
        GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE);
#endif
  }
  gst_caps_unref (caps);

  if (!vtdec->session || !prevcaps ||
      !gst_caps_is_equal (prevcaps, output_state->caps)) {
    /* A backend change may already have invalidated the previous session. */
    gboolean renegotiating = prevcaps != NULL;

    GST_INFO_OBJECT (vtdec,
        "negotiated output format %" GST_PTR_FORMAT " previous %"
        GST_PTR_FORMAT, output_state->caps, prevcaps);

    /* Recreate a missing session or if something other than framerate changed. */
    if (!vtdec->session ||
        gst_vtdec_needs_new_session (prevcaps, output_state->caps)) {
      if (vtdec->session)
        gst_vtdec_invalidate_session (vtdec);

      err = gst_vtdec_create_session (vtdec, format, TRUE);

      if (err == noErr) {
        GST_INFO_OBJECT (vtdec, "created decoder session");
      } else if (err == kVTVideoDecoderNotAvailableNowErr && renegotiating) {
        GST_WARNING_OBJECT (vtdec, "hw decoder not available anymore");
        err = gst_vtdec_create_session (vtdec, format, FALSE);
      }

      if (err != noErr) {
        GST_ELEMENT_ERROR (vtdec, RESOURCE, FAILED, (NULL),
            ("VTDecompressionSessionCreate returned %d", (int) err));
      }
    } else {
      GST_INFO_OBJECT (vtdec, "no need to recreate VT session for this change");
    }
  }
  gst_video_codec_state_unref (output_state);

  if (vtdec->texture_cache != NULL) {
    gboolean clear_texture_cache = FALSE;

#ifdef HAVE_GST_GL
    if (GST_IS_VIDEO_TEXTURE_CACHE_GL (vtdec->texture_cache)
        && !output_textures)
      clear_texture_cache = TRUE;
#endif
#ifdef APPLEMEDIA_MOLTENVK
    if (GST_IS_VIDEO_TEXTURE_CACHE_VULKAN (vtdec->texture_cache)
        && !output_vulkan)
      clear_texture_cache = TRUE;
#endif

    if (clear_texture_cache) {
      g_object_unref (vtdec->texture_cache);
      vtdec->texture_cache = NULL;
    }
  }

  if (err == noErr) {
#ifdef HAVE_GST_GL
    if (output_textures) {
      GstVideoTextureCacheGL *cache_gl = NULL;

      if (vtdec->texture_cache)
        cache_gl = GST_VIDEO_TEXTURE_CACHE_GL (vtdec->texture_cache);

      /* call this regardless of whether caps have changed or not since a new
       * local context could have become available
       */
      if (!vtdec->ctxh)
        vtdec->ctxh = gst_gl_context_helper_new (GST_ELEMENT (vtdec));
      gst_gl_context_helper_ensure_context (vtdec->ctxh);

      GST_INFO_OBJECT (vtdec, "pushing GL textures, context %p old context %p",
          vtdec->ctxh->context, cache_gl ? cache_gl->ctx : NULL);

      if (cache_gl && cache_gl->ctx != vtdec->ctxh->context) {
        g_object_unref (vtdec->texture_cache);
        vtdec->texture_cache = NULL;
      }
      if (!vtdec->texture_cache) {
        vtdec->texture_cache =
            gst_video_texture_cache_gl_new (vtdec->ctxh->context);
        setup_texture_cache (vtdec, format);
      }
    }
#endif
#ifdef APPLEMEDIA_MOLTENVK
    if (output_vulkan) {
      GstVideoTextureCacheVulkan *cache_vulkan = NULL;

      if (vtdec->texture_cache)
        cache_vulkan = GST_VIDEO_TEXTURE_CACHE_VULKAN (vtdec->texture_cache);

      gst_vulkan_ensure_element_data (GST_ELEMENT (vtdec), NULL,
          &vtdec->instance);

      if (!gst_vulkan_ensure_element_device (GST_ELEMENT (vtdec),
              vtdec->instance, &vtdec->device, 0)) {
        return FALSE;
      }

      gst_vtdec_warn_moltenvk_argument_buffers (vtdec);

      GST_INFO_OBJECT (vtdec, "pushing vulkan images, device %" GST_PTR_FORMAT
          " old device %" GST_PTR_FORMAT, vtdec->device,
          cache_vulkan ? cache_vulkan->device : NULL);

      if (cache_vulkan && cache_vulkan->device != vtdec->device) {
        g_object_unref (vtdec->texture_cache);
        vtdec->texture_cache = NULL;
      }
      if (!vtdec->texture_cache) {
        vtdec->texture_cache =
            gst_video_texture_cache_vulkan_new (vtdec->device);
        setup_texture_cache (vtdec, format);
      }
    }
#endif
  }

  if (prevcaps)
    gst_caps_unref (prevcaps);

  if (err != noErr)
    return FALSE;

  return GST_VIDEO_DECODER_CLASS (gst_vtdec_parent_class)->negotiate (decoder);
}

static gboolean
gst_vtdec_hevc_codec_data_has_alpha (GstVtdec * vtdec, GstBuffer * codec_data)
{
  GstH265Parser *parser = NULL;
  GstH265DecoderConfigRecord *config = NULL;
  GstMapInfo map;
  GstH265VPS vps;
  GstH265SPS sps_bl;
  GstH265SPS sps_el;
  gboolean vps_parsed = FALSE;
  gboolean sps_bl_parsed = FALSE;
  gboolean sps_el_parsed = FALSE;
  gboolean has_alpha = FALSE;

  if (!codec_data || !gst_buffer_map (codec_data, &map, GST_MAP_READ))
    return FALSE;

  parser = gst_h265_parser_new ();

  if (gst_h265_parser_parse_decoder_config_record (parser, map.data, map.size,
          &config) != GST_H265_PARSER_OK || !config)
    goto out;

  /* Apple HEVC Video with Alpha Interoperability Profile */
  for (gint i = 0; i < config->nalu_array->len; i++) {
    GstH265DecoderConfigRecordNalUnitArray *array =
        &g_array_index (config->nalu_array,
        GstH265DecoderConfigRecordNalUnitArray, i);

    for (gint j = 0; j < array->nalu->len; j++) {
      GstH265NalUnit *nalu = &g_array_index (array->nalu, GstH265NalUnit, j);

      switch (nalu->type) {
        case GST_H265_NAL_VPS:
          if (gst_h265_parser_parse_vps (parser, nalu,
                  &vps) == GST_H265_PARSER_OK) {
            if (vps.max_layers_minus1 == 1 && vps.vps_extension &&
                vps.vps_extension_params.valid &&
                vps.vps_extension_params.scalability_id[1]
                [GST_H265_SCALABILITY_ID_AUX_ID]
                == GST_H265_AUX_ALPHA) {
              vps_parsed = TRUE;
            }
          }
          break;
        case GST_H265_NAL_SPS:
          if (nalu->layer_id == 0) {
            if (gst_h265_parser_parse_sps (parser,
                    nalu, &sps_bl, FALSE) == GST_H265_PARSER_OK) {
              sps_bl_parsed = TRUE;
            }
          } else if (nalu->layer_id == 1) {
            if (gst_h265_parser_parse_sps (parser,
                    nalu, &sps_el, FALSE) == GST_H265_PARSER_OK) {
              sps_el_parsed = TRUE;
            }
          }
          break;
        default:
          break;
      }
    }
  }

  if (vps_parsed && sps_bl_parsed && sps_el_parsed) {
    has_alpha = TRUE;

    /* Resolution should be identical */
    if (sps_bl.width != sps_el.width || sps_bl.height != sps_el.height)
      has_alpha = FALSE;

    if (has_alpha) {
      /* 8bits 4:2:0 */
      if (sps_bl.chroma_format_idc != 1 ||
          sps_bl.bit_depth_luma_minus8 != 0 ||
          sps_el.chroma_format_idc != 1 || sps_el.bit_depth_luma_minus8 != 0) {
        has_alpha = FALSE;
      }
    }

    if (has_alpha) {
      const GstH265ProfileTierLevel *ptl = &sps_bl.profile_tier_level;
      /* Should be main profile compatible */
      if (ptl->profile_idc != GST_H265_PROFILE_IDC_MAIN
          && ptl->profile_compatibility_flag[GST_H265_PROFILE_IDC_MAIN] == 0) {
        has_alpha = FALSE;
      }
    }

    if (has_alpha) {
      const GstH265ProfileTierLevel *ptl = &sps_el.profile_tier_level;
      /* Should be main profile compatible */
      if (ptl->profile_idc != GST_H265_PROFILE_IDC_MAIN
          && ptl->profile_compatibility_flag[GST_H265_PROFILE_IDC_MAIN] == 0) {
        has_alpha = FALSE;
      }
    }
  }

out:
  if (config)
    gst_h265_decoder_config_record_free (config);

  gst_h265_parser_free (parser);
  gst_buffer_unmap (codec_data, &map);

  return has_alpha;
}

static gboolean
gst_vtdec_set_format (GstVideoDecoder * decoder, GstVideoCodecState * state)
{
  gboolean negotiate_now = TRUE;
  gboolean jpeg_software = FALSE;
  gboolean ret;
  int reorder_queue_size = 0;
  GstStructure *structure;
  CMVideoCodecType cm_format = VTDEC_CM_FORMAT_NONE;
  CMFormatDescriptionRef format_description = NULL;
  const char *caps_name;
  GstVtdec *vtdec = GST_VTDEC (decoder);
  GstVtdecClass *klass = GST_VTDEC_GET_CLASS (vtdec);

  GST_DEBUG_OBJECT (vtdec, "set_format");

  structure = gst_caps_get_structure (state->caps, 0);
  caps_name = gst_structure_get_name (structure);

  if (klass->cm_format != VTDEC_CM_FORMAT_NONE) {
    cm_format = klass->cm_format;
  } else if (!strcmp (caps_name, "video/x-h264")) {
    cm_format = kCMVideoCodecType_H264;
  } else if (!strcmp (caps_name, "video/x-h265")) {
    cm_format = kCMVideoCodecType_HEVC;
  } else if (!strcmp (caps_name, "video/mpeg")) {
    cm_format = kCMVideoCodecType_MPEG2Video;
  } else if (!strcmp (caps_name, "image/jpeg")) {
    cm_format = kCMVideoCodecType_JPEG;
  } else if (!strcmp (caps_name, "video/x-vp9")) {
    cm_format = kCMVideoCodecType_VP9;
  } else if (!strcmp (caps_name, "video/x-av1")) {
    cm_format = kCMVideoCodecType_AV1;
  }

  if (!strcmp (caps_name, "video/x-prores")) {
    const char *variant = gst_structure_get_string (structure, "variant");

    if (variant)
      cm_format = gst_vtutil_codec_type_from_prores_variant (variant);

    if (cm_format == GST_kCMVideoCodecType_Some_AppleProRes) {
      GST_ERROR_OBJECT (vtdec, "Invalid ProRes variant %s", variant);
      return FALSE;
    }
  } else if (cm_format == GST_kCMVideoCodecType_Some_AppleProRes) {
    GST_ERROR_OBJECT (vtdec, "Expected video/x-prores caps, got %"
        GST_PTR_FORMAT, state->caps);
    return FALSE;
  }

  if (cm_format == kCMVideoCodecType_AV1) {
    if (state->codec_data
        && gst_vtdec_av1_codec_data_has_obu (state->codec_data)) {
      vtdec->av1_needs_sequence_header = FALSE;
      GST_INFO_OBJECT (vtdec, "AV1 codec_data includes sequence header OBU");
    } else {
      vtdec->av1_needs_sequence_header = TRUE;
      GST_INFO_OBJECT (vtdec,
          "Setting up for AV1 - will wait for sequence header");
    }
  }

  if (cm_format == VTDEC_CM_FORMAT_NONE) {
    GST_ERROR_OBJECT (vtdec, "Unsupported caps %" GST_PTR_FORMAT, state->caps);
    return FALSE;
  }

  if (cm_format == kCMVideoCodecType_JPEG) {
    gint sof = 0;

    /* Hardware JPEG decoding has been observed to reject SOF 1/2 even though
     * session creation succeeds. VideoToolbox has no public per-SOF
     * capability query, and the asynchronous decode error does not trigger a
     * software retry here. Select software up front for non-baseline JPEG.
     * When upstream omits sof-marker, retain the existing hardware preference. */
    gst_structure_get_int (structure, "sof-marker", &sof);
    if (sof < 0 || sof > 2 || (klass->require_hardware && sof != 0)) {
      GST_ERROR_OBJECT (vtdec, "Unsupported JPEG SOF %d", sof);
      return FALSE;
    }
    jpeg_software = sof != 0;
  }

  if ((cm_format == kCMVideoCodecType_H264
          || cm_format == kCMVideoCodecType_HEVC
          || cm_format == kCMVideoCodecType_HEVCWithAlpha)
      && state->codec_data == NULL) {
    GST_INFO_OBJECT (vtdec, "waiting for codec_data before negotiation");
    negotiate_now = FALSE;
  } else if (cm_format == kCMVideoCodecType_VP9) {
    negotiate_now = gst_vtdec_build_vp9_vpcc_from_caps (vtdec, state->caps);
  }

  if (cm_format == kCMVideoCodecType_HEVC
      && gst_vtdec_hevc_codec_data_has_alpha (vtdec, state->codec_data)) {
    GST_INFO_OBJECT (vtdec, "Detected HEVC+Alpha profile");
    cm_format = kCMVideoCodecType_HEVCWithAlpha;
  }

  if (cm_format == kCMVideoCodecType_AV1 && vtdec->av1_needs_sequence_header) {
    GST_INFO_OBJECT (vtdec,
        "waiting for AV1 sequence header before negotiation");
    negotiate_now = FALSE;
  }

  GST_DEBUG_OBJECT (vtdec,
      "recognized %s as VideoToolbox codec %" GST_FOURCC_FORMAT, caps_name,
      GST_FOURCC_ARGS (GUINT32_FROM_BE (cm_format)));

  /* Backend selection can change without changing the output caps. */
  if (vtdec->session && vtdec->jpeg_software != jpeg_software) {
    gst_vtdec_drain_decoder (decoder, FALSE);
    gst_vtdec_invalidate_session (vtdec);
  }
  vtdec->jpeg_software = jpeg_software;
  vtdec->cm_format = cm_format;

  gst_video_info_from_caps (&vtdec->video_info, state->caps);

  if (negotiate_now &&
      !gst_vtdec_compute_reorder_queue_size (vtdec, cm_format,
          state->codec_data, &reorder_queue_size)) {
    GST_INFO_OBJECT (vtdec, "Failed to compute reorder queue size");
    return FALSE;
  }

  if (state->codec_data) {
    format_description = create_format_description_from_codec_data (vtdec,
        cm_format, state->codec_data);
  } else {
    format_description = create_format_description (vtdec, cm_format);
  }

  if (vtdec->format_description)
    CFRelease (vtdec->format_description);
  vtdec->format_description = format_description;

  if (vtdec->input_state)
    gst_video_codec_state_unref (vtdec->input_state);
  vtdec->input_state = gst_video_codec_state_ref (state);

  g_atomic_int_set (&vtdec->require_reset, FALSE);

  if (!negotiate_now)
    return TRUE;

  ret = gst_vtdec_negotiate (decoder);

  g_mutex_lock (&vtdec->queue_mutex);
  vtdec->reorder_queue_size = reorder_queue_size;
  g_mutex_unlock (&vtdec->queue_mutex);
  gst_vtdec_set_latency (vtdec);

  return ret;
}

static gboolean
gst_vtdec_flush (GstVideoDecoder * decoder)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);

  GST_DEBUG_OBJECT (vtdec, "flush");

  gst_vtdec_drain_decoder (GST_VIDEO_DECODER_CAST (vtdec), TRUE);

  vtdec->downstream_ret = GST_FLOW_OK;

  return TRUE;
}

static GstFlowReturn
gst_vtdec_finish (GstVideoDecoder * decoder)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);

  GST_DEBUG_OBJECT (vtdec, "finish");

  return gst_vtdec_drain_decoder (GST_VIDEO_DECODER_CAST (vtdec), FALSE);
}

static GstFlowReturn
gst_vtdec_drain (GstVideoDecoder * decoder)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);

  GST_DEBUG_OBJECT (vtdec, "drain");

  gst_vtdec_finish (decoder);
  gst_vtdec_flush (decoder);

  return GST_FLOW_OK;
}

static gboolean
gst_vtdec_sink_event (GstVideoDecoder * decoder, GstEvent * event)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);
  GstEventType type = GST_EVENT_TYPE (event);
  gboolean ret;

  switch (type) {
    case GST_EVENT_FLUSH_START:
      GST_DEBUG_OBJECT (vtdec, "flush start received, setting flushing flag");

      g_mutex_lock (&vtdec->queue_mutex);
      vtdec->is_flushing = TRUE;
      g_cond_signal (&vtdec->queue_cond);
      g_mutex_unlock (&vtdec->queue_mutex);
      break;
    default:
      break;
  }

  ret =
      GST_VIDEO_DECODER_CLASS (gst_vtdec_parent_class)->sink_event (decoder,
      event);

  return ret;
}

static GstStateChangeReturn
gst_vtdec_change_state (GstElement * element, GstStateChange transition)
{
  GstVtdec *self = GST_VTDEC (element);

  if (transition == GST_STATE_CHANGE_PAUSED_TO_READY) {
    GST_DEBUG_OBJECT (self, "pausing output loop on PAUSED->READY");
    gst_vtdec_pause_output_loop (self);
  }

  return GST_ELEMENT_CLASS (gst_vtdec_parent_class)->change_state (element,
      transition);
}

static gboolean
gst_vtdec_reset_session (GstVtdec * vtdec)
{
  GstVideoDecoder *decoder = GST_VIDEO_DECODER_CAST (vtdec);
  GstVideoCodecState *output_state;
  GstVideoFormat format;
  OSStatus status;

  if (!vtdec->session) {
    GST_ERROR_OBJECT (vtdec, "Cannot reset without a valid session!");
    return FALSE;
  }

  output_state = gst_video_decoder_get_output_state (decoder);
  if (!output_state) {
    GST_ERROR_OBJECT (vtdec,
        "Cannot reset session without a current output state!");
    return FALSE;
  }

  gst_vtdec_invalidate_session (vtdec);

  format = GST_VIDEO_INFO_FORMAT (&output_state->info);
  gst_video_codec_state_unref (output_state);

  status = gst_vtdec_create_session (vtdec, format, TRUE);
  if (status == noErr) {
    GST_INFO_OBJECT (vtdec, "reset decoder session");
  } else if (status == kVTVideoDecoderNotAvailableNowErr) {
    GST_WARNING_OBJECT (vtdec, "hw decoder not available after reset");
    status = gst_vtdec_create_session (vtdec, format, FALSE);
  }

  if (status != noErr) {
    GST_ERROR_OBJECT (vtdec,
        "Could not reset decoder session, VTDecompressionSessionCreate returned %d",
        (int) status);
    return FALSE;
  }

  g_atomic_int_set (&vtdec->require_reset, FALSE);

  return TRUE;
}

static GstFlowReturn
gst_vtdec_handle_frame (GstVideoDecoder * decoder, GstVideoCodecFrame * frame)
{
  OSStatus status;
  CMSampleBufferRef cm_sample_buffer = NULL;
  VTDecodeFrameFlags input_flags;
  GstVtdec *vtdec = GST_VTDEC (decoder);
  GstFlowReturn ret = GST_FLOW_OK;
  int decode_frame_number = frame->decode_frame_number;
  GstTaskState task_state;

  GST_LOG_OBJECT (vtdec, "got input frame %d", decode_frame_number);

  if (vtdec->format_description == NULL) {
    ret = GST_FLOW_NOT_NEGOTIATED;
    goto drop;
  }

  if (g_atomic_int_get (&vtdec->require_reset)) {
    GST_DEBUG_OBJECT (vtdec, "Resetting session due to decoder error");
    gst_video_decoder_request_sync_point (decoder, frame,
        GST_VIDEO_DECODER_REQUEST_SYNC_POINT_DISCARD_INPUT);

    if (!gst_vtdec_reset_session (vtdec)) {
      ret = GST_FLOW_ERROR;
      goto drop;
    }
  }

  /* Check if we need to extract AV1 sequence header for delayed initialization */
  if (vtdec->av1_needs_sequence_header && vtdec->session == NULL) {
    if (gst_vtdec_handle_av1_sequence_header (vtdec, frame)) {
      int reorder_queue_size = 0;
      gboolean negotiated;

      GST_INFO_OBJECT (vtdec,
          "Successfully initialized AV1 decoder with sequence header");
      vtdec->av1_needs_sequence_header = FALSE;

      /* Recreate the format description with the sequence header OBU */
      if (vtdec->format_description)
        CFRelease (vtdec->format_description);

      vtdec->format_description =
          create_format_description_from_codec_data (vtdec,
          vtdec->cm_format, vtdec->input_state->codec_data);

      if (!vtdec->format_description) {
        GST_ERROR_OBJECT (vtdec,
            "Failed to create format description with sequence header");
        ret = GST_FLOW_NOT_NEGOTIATED;
        goto drop;
      }

      /* Compute reorder queue size for AV1 */
      if (!gst_vtdec_compute_reorder_queue_size (vtdec, vtdec->cm_format,
              vtdec->input_state->codec_data, &reorder_queue_size)) {
        GST_ERROR_OBJECT (vtdec,
            "Failed to compute reorder queue size for AV1");
        ret = GST_FLOW_NOT_NEGOTIATED;
        goto drop;
      }

      /* Now negotiate with the complete format description */
      negotiated = gst_vtdec_negotiate (decoder);

      g_mutex_lock (&vtdec->queue_mutex);
      vtdec->reorder_queue_size = reorder_queue_size;
      g_mutex_unlock (&vtdec->queue_mutex);
      gst_vtdec_set_latency (vtdec);

      if (!negotiated) {
        GST_ERROR_OBJECT (vtdec,
            "Failed to negotiate after AV1 sequence header");
        ret = GST_FLOW_NOT_NEGOTIATED;
        goto drop;
      }
    } else {
      GST_DEBUG_OBJECT (vtdec,
          "Waiting for AV1 sequence header, dropping frame");
      ret = GST_FLOW_OK;
      goto drop;
    }
  }

  /* Negotiate now so that we know whether we need to use the GL upload meta or not.
   * gst_vtenc_negotiate() will drain before attempting to negotiate. */
  if (gst_pad_check_reconfigure (decoder->srcpad)) {
    if (!gst_vtdec_negotiate (decoder)) {
      gst_pad_mark_reconfigure (decoder->srcpad);
      if (GST_PAD_IS_FLUSHING (decoder->srcpad))
        ret = GST_FLOW_FLUSHING;
      else
        ret = GST_FLOW_NOT_NEGOTIATED;
      goto drop;
    }
  }

  task_state = gst_pad_get_task_state (GST_VIDEO_DECODER_SRC_PAD (vtdec));
  if (task_state == GST_TASK_STOPPED || task_state == GST_TASK_PAUSED) {
    /* Abort if our loop failed to push frames downstream... */
    if (vtdec->downstream_ret != GST_FLOW_OK) {
      GST_DEBUG_OBJECT (vtdec,
          "Output loop stopped because of %s, ignoring frame",
          gst_flow_get_name (vtdec->downstream_ret));

      ret = vtdec->downstream_ret;
      goto drop;
    }

    /* ...or if it stopped because of the flushing flag while the queue
     * was empty, in which case we didn't get GST_FLOW_FLUSHING... */
    g_mutex_lock (&vtdec->queue_mutex);
    if (vtdec->is_flushing) {
      g_mutex_unlock (&vtdec->queue_mutex);
      GST_DEBUG_OBJECT (vtdec, "Flushing flag set, ignoring frame");
      ret = GST_FLOW_FLUSHING;
      goto drop;
    }
    g_mutex_unlock (&vtdec->queue_mutex);

    /* .. or if it refuses to resume - e.g. it was stopped instead of paused */
    if (!gst_vtdec_ensure_output_loop (vtdec)) {
      GST_ERROR_OBJECT (vtdec, "Output loop failed to resume");
      ret = GST_FLOW_ERROR;
      goto drop;
    }
  }

  /* Don't process too many frames ahead AND make sure to not push if some other thread
   * triggers draining (e.g. output loop via a frame push), as there's nothing stopping
   * the input from going full throttle then.  */
  GST_VIDEO_DECODER_STREAM_UNLOCK (vtdec);
  g_mutex_lock (&vtdec->queue_mutex);
  while ((gst_vec_deque_get_length (vtdec->reorder_queue) >
          vtdec->reorder_queue_size * 2 + 1 || vtdec->is_draining)
      && !vtdec->is_flushing) {
    g_cond_wait (&vtdec->queue_cond, &vtdec->queue_mutex);
  }

  /* Drop immediately if flushing was triggered from elsewhere */
  if (vtdec->is_flushing) {
    g_mutex_unlock (&vtdec->queue_mutex);
    GST_DEBUG_OBJECT (vtdec, "Flushing flag set, ignoring frame");
    GST_VIDEO_DECODER_STREAM_LOCK (vtdec);
    ret = GST_FLOW_FLUSHING;
    goto drop;
  }

  g_mutex_unlock (&vtdec->queue_mutex);
  GST_VIDEO_DECODER_STREAM_LOCK (vtdec);

  /* don't bother enabling kVTDecodeFrame_EnableTemporalProcessing at all since
   * it's not mandatory for the underlying VT codec to respect it. KISS and do
   * reordering ourselves. */
  input_flags = kVTDecodeFrame_EnableAsynchronousDecompression;

  cm_sample_buffer =
      cm_sample_buffer_from_gst_buffer (vtdec, frame->input_buffer);

  status = VTDecompressionSessionDecodeFrame (vtdec->session, cm_sample_buffer,
      input_flags, frame, NULL);

  GST_LOG_OBJECT (vtdec, "VTDecompressionSessionDecodeFrame returned: %d",
      status);

  /* kVTInvalidSessionErr is usually returned on iOS if the application goes
   * into background mode, if so, we can reset the session and request an
   * intra frame to continue decoding.
   *
   * kVTVideoDecoderMalfunctionErr is returned for some unknown reason. It is
   * only seen on iOS so far, but could also happen on macOS.
   */
  if (status == kVTInvalidSessionErr ||
#if TARGET_OS_OSX
      status == codecErr ||
#endif
      status == kVTVideoDecoderMalfunctionErr) {
    GST_WARNING_OBJECT (vtdec,
        "DecodeFrame returned %i, resetting session", status);
    if (!gst_vtdec_reset_session (vtdec)) {
      ret = GST_FLOW_ERROR;
      gst_video_decoder_drop_frame (decoder, frame);
      goto out;
    }

    gst_video_decoder_request_sync_point (decoder, frame,
        GST_VIDEO_DECODER_REQUEST_SYNC_POINT_DISCARD_INPUT);
    gst_video_decoder_drop_frame (decoder, frame);
    ret = GST_FLOW_OK;
    goto out;
  }

  if (status != noErr) {
    GST_VIDEO_DECODER_ERROR (vtdec, 1, STREAM, DECODE,
        ("Failed to decode frame"),
        ("VTDecompressionSessionDecodeFrame returned %d", (int) status), ret);
    goto out;
  }

  GST_LOG_OBJECT (vtdec, "submitted input frame %d", decode_frame_number);
  frame = NULL;

out:
  if (cm_sample_buffer)
    CFRelease (cm_sample_buffer);
  return ret;

drop:
  gst_video_decoder_release_frame (decoder, frame);
  goto out;
}

static void
gst_vtdec_invalidate_session (GstVtdec * vtdec)
{
  g_return_if_fail (vtdec->session);

  VTDecompressionSessionInvalidate (vtdec->session);
  CFRelease (vtdec->session);
  vtdec->session = NULL;
}

static OSStatus
gst_vtdec_create_session (GstVtdec * vtdec, GstVideoFormat format,
    gboolean enable_hardware)
{
  CFMutableDictionaryRef output_image_buffer_attrs;
  CFDictionaryRef iosurface_properties;
  VTDecompressionOutputCallbackRecord callback;
  CFMutableDictionaryRef videoDecoderSpecification;
  OSStatus status;
  guint32 cv_format = gst_video_format_to_cvpixelformat (format);

  g_return_val_if_fail (vtdec->session == NULL, FALSE);

  if (vtdec->cm_format == kCMVideoCodecType_JPEG &&
      format == GST_VIDEO_FORMAT_NV12)
    cv_format = kCVPixelFormatType_420YpCbCr8BiPlanarFullRange;

  enable_hardware = enable_hardware && !vtdec->jpeg_software;
  GST_INFO_OBJECT (vtdec, "creating session with hardware decoding %s",
      enable_hardware ? "enabled" : "disabled");

  videoDecoderSpecification =
      CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
      &kCFTypeDictionaryValueCallBacks);

#if GST_VTDEC_HAVE_HW_DECODER_SPEC
  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ()) {
    gst_vtutil_dict_set_boolean (videoDecoderSpecification,
        kVTVideoDecoderSpecification_EnableHardwareAcceleratedVideoDecoder,
        enable_hardware);
    if (enable_hardware && GST_VTDEC_GET_CLASS (vtdec)->require_hardware)
      gst_vtutil_dict_set_boolean (videoDecoderSpecification,
          kVTVideoDecoderSpecification_RequireHardwareAcceleratedVideoDecoder,
          TRUE);
  }
#endif

  output_image_buffer_attrs =
      CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
      &kCFTypeDictionaryValueCallBacks);
  gst_vtutil_dict_set_i32 (output_image_buffer_attrs,
      kCVPixelBufferPixelFormatTypeKey, cv_format);
  gst_vtutil_dict_set_i32 (output_image_buffer_attrs, kCVPixelBufferWidthKey,
      vtdec->video_info.width);
  gst_vtutil_dict_set_i32 (output_image_buffer_attrs, kCVPixelBufferHeightKey,
      vtdec->video_info.height);
  iosurface_properties = CFDictionaryCreate (NULL, NULL, NULL, 0,
      &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue (output_image_buffer_attrs,
      kCVPixelBufferIOSurfacePropertiesKey, iosurface_properties);
  CFRelease (iosurface_properties);

  callback.decompressionOutputCallback = gst_vtdec_session_output_callback;
  callback.decompressionOutputRefCon = vtdec;

  status = VTDecompressionSessionCreate (NULL, vtdec->format_description,
      videoDecoderSpecification, output_image_buffer_attrs, &callback,
      &vtdec->session);

  if (videoDecoderSpecification)
    CFRelease (videoDecoderSpecification);

  CFRelease (output_image_buffer_attrs);

  return status;
}

static gboolean
gst_vtdec_build_vp9_vpcc_from_caps (GstVtdec * vtdec, GstCaps * caps)
{
  GST_INFO_OBJECT (vtdec, "gst_vtdec_build_vp9_vpcc_from_caps");

  vtdec->vp9_vpcc = gst_codec_utils_vpx_create_vpcc_from_caps (caps);
  return vtdec->vp9_vpcc != NULL;
}

static CMFormatDescriptionRef
create_format_description (GstVtdec * vtdec, CMVideoCodecType cm_format)
{
  OSStatus status;
  CMFormatDescriptionRef format_description = NULL;
  CFMutableDictionaryRef extensions = NULL;
  GstMapInfo map;

  if (vtdec->vp9_vpcc) {
    if (!gst_buffer_map (vtdec->vp9_vpcc, &map, GST_MAP_READ))
      return NULL;

    CFMutableDictionaryRef atoms = CFDictionaryCreateMutable (NULL, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    gst_vtutil_dict_set_data (atoms, CFSTR ("vpcC"), map.data, map.size);
    gst_buffer_unmap (vtdec->vp9_vpcc, &map);

    extensions =
        CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    gst_vtutil_dict_set_object (extensions,
        CFSTR ("SampleDescriptionExtensionAtoms"), (CFTypeRef *) atoms);
  }

  status = CMVideoFormatDescriptionCreate (NULL,
      cm_format, vtdec->video_info.width, vtdec->video_info.height,
      extensions, &format_description);

  if (extensions)
    CFRelease (extensions);

  if (status != noErr)
    return NULL;

  return format_description;
}

static CMFormatDescriptionRef
create_format_description_from_codec_data (GstVtdec * vtdec,
    CMVideoCodecType cm_format, GstBuffer * codec_data)
{
  CMFormatDescriptionRef fmt_desc;
  CFMutableDictionaryRef extensions, par, atoms;
  GstMapInfo map;
  OSStatus status;

  /* Extensions dict */
  extensions =
      CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
      &kCFTypeDictionaryValueCallBacks);
  gst_vtutil_dict_set_string (extensions,
      CFSTR ("CVImageBufferChromaLocationBottomField"), "left");
  gst_vtutil_dict_set_string (extensions,
      CFSTR ("CVImageBufferChromaLocationTopField"), "left");
  gst_vtutil_dict_set_boolean (extensions, CFSTR ("FullRangeVideo"), FALSE);

  /* CVPixelAspectRatio dict */
  par = CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
      &kCFTypeDictionaryValueCallBacks);
  gst_vtutil_dict_set_i32 (par, CFSTR ("HorizontalSpacing"),
      vtdec->video_info.par_n);
  gst_vtutil_dict_set_i32 (par, CFSTR ("VerticalSpacing"),
      vtdec->video_info.par_d);
  gst_vtutil_dict_set_object (extensions, CFSTR ("CVPixelAspectRatio"),
      (CFTypeRef *) par);

  /* SampleDescriptionExtensionAtoms dict */
  gst_buffer_map (codec_data, &map, GST_MAP_READ);
  atoms = CFDictionaryCreateMutable (NULL, 0, &kCFTypeDictionaryKeyCallBacks,
      &kCFTypeDictionaryValueCallBacks);

  if (cm_format == kCMVideoCodecType_HEVC
      || cm_format == kCMVideoCodecType_HEVCWithAlpha)
    gst_vtutil_dict_set_data (atoms, CFSTR ("hvcC"), map.data, map.size);
  else if (cm_format == kCMVideoCodecType_AV1) {
    GstBuffer *av1c = NULL;
    GstMapInfo av1c_map;
    GstAV1DecoderConfigRecord *config = NULL;
    GstAV1Parser *parser = NULL;

    GST_INFO_OBJECT (vtdec, "Creating av1C atom for VideoToolbox");

    parser = gst_av1_parser_new ();
    if (parser) {
      gst_av1_parser_reset (parser, FALSE);
      gst_av1_parser_parse_decoder_config_record (parser, map.data, map.size,
          &config);
    }

    GstMapInfo seq_map = { 0, };
    if (parser && vtdec->av1_sequence_header_obu &&
        (!config || !gst_vtdec_av1_config_record_has_seq_hdr_obu (config))) {
      if (!gst_buffer_map (vtdec->av1_sequence_header_obu, &seq_map,
              GST_MAP_READ)) {
        GST_WARNING_OBJECT (vtdec, "Failed to map sequence header OBU");
      } else
          if (!gst_av1_parser_create_decoder_config_record_from_sequence_header
          (parser, seq_map.data, seq_map.size, &config)) {
        GST_WARNING_OBJECT (vtdec,
            "Failed to create/update AV1 decoder config from sequence header OBU");
      }
    }

    if (parser)
      gst_av1_parser_free (parser);

    if (config) {
      av1c = gst_av1_create_decoder_config_record_buffer (config);
      gst_av1_decoder_config_record_free (config);
    }
    if (seq_map.data)
      gst_buffer_unmap (vtdec->av1_sequence_header_obu, &seq_map);
    if (!av1c) {
      GST_ERROR_OBJECT (vtdec, "Failed to build av1C from codec_data");
      gst_buffer_unmap (codec_data, &map);
      CFRelease (atoms);
      CFRelease (extensions);
      return NULL;
    }

    if (!gst_buffer_map (av1c, &av1c_map, GST_MAP_READ)) {
      gst_buffer_unref (av1c);
      gst_buffer_unmap (codec_data, &map);
      CFRelease (atoms);
      CFRelease (extensions);
      return NULL;
    }

    gst_vtutil_dict_set_data (atoms, CFSTR ("av1C"), av1c_map.data,
        av1c_map.size);
    gst_buffer_unmap (av1c, &av1c_map);
    gst_buffer_unref (av1c);
  } else {
    gst_vtutil_dict_set_data (atoms, CFSTR ("avcC"), map.data, map.size);
  }

  gst_vtutil_dict_set_object (extensions,
      CFSTR ("SampleDescriptionExtensionAtoms"), (CFTypeRef *) atoms);
  gst_buffer_unmap (codec_data, &map);

  status = CMVideoFormatDescriptionCreate (NULL,
      cm_format, vtdec->video_info.width, vtdec->video_info.height,
      extensions, &fmt_desc);

  if (extensions)
    CFRelease (extensions);

  if (status == noErr)
    return fmt_desc;
  else
    return NULL;
}

/* Custom FreeBlock function for CMBlockBuffer */
static void
cm_block_buffer_freeblock (void *refCon, void *doomedMemoryBlock,
    size_t sizeInBytes)
{
  GstMapInfo *info = (GstMapInfo *) refCon;
  GstMemory *mem = info->memory;

  gst_memory_unmap (mem, info);
  gst_memory_unref (mem);
  g_slice_free (GstMapInfo, info);
}

static CMBlockBufferRef
cm_block_buffer_from_gst_buffer (GstBuffer * buf, GstMapFlags flags)
{
  OSStatus status;
  CMBlockBufferRef bbuf;
  CMBlockBufferCustomBlockSource blockSource;
  guint memcount, i;

  /* Initialize custom block source structure */
  blockSource.version = kCMBlockBufferCustomBlockSourceVersion;
  blockSource.AllocateBlock = NULL;
  blockSource.FreeBlock = cm_block_buffer_freeblock;

  /* Determine number of memory blocks */
  memcount = gst_buffer_n_memory (buf);
  status = CMBlockBufferCreateEmpty (NULL, memcount, 0, &bbuf);
  if (status != kCMBlockBufferNoErr) {
    GST_ERROR ("CMBlockBufferCreateEmpty returned %d", (int) status);
    return NULL;
  }

  /* Go over all GstMemory objects and add them to the CMBlockBuffer */
  for (i = 0; i < memcount; ++i) {
    GstMemory *mem;
    GstMapInfo *info;

    mem = gst_buffer_get_memory (buf, i);

    info = g_slice_new (GstMapInfo);
    if (!gst_memory_map (mem, info, flags)) {
      GST_ERROR ("failed mapping memory");
      g_slice_free (GstMapInfo, info);
      gst_memory_unref (mem);
      CFRelease (bbuf);
      return NULL;
    }

    blockSource.refCon = info;
    status =
        CMBlockBufferAppendMemoryBlock (bbuf, info->data, info->size, NULL,
        &blockSource, 0, info->size, 0);
    if (status != kCMBlockBufferNoErr) {
      GST_ERROR ("CMBlockBufferAppendMemoryBlock returned %d", (int) status);
      gst_memory_unmap (mem, info);
      g_slice_free (GstMapInfo, info);
      gst_memory_unref (mem);
      CFRelease (bbuf);
      return NULL;
    }
  }

  return bbuf;
}

static CMSampleBufferRef
cm_sample_buffer_from_gst_buffer (GstVtdec * vtdec, GstBuffer * buf)
{
  OSStatus status;
  CMBlockBufferRef bbuf = NULL;
  CMSampleBufferRef sbuf = NULL;
  CMSampleTimingInfo sample_timing;
  CMSampleTimingInfo time_array[1];

  g_return_val_if_fail (vtdec->format_description, NULL);

  /* create a block buffer */
  bbuf = cm_block_buffer_from_gst_buffer (buf, GST_MAP_READ);
  if (bbuf == NULL) {
    GST_ELEMENT_ERROR (vtdec, RESOURCE, FAILED, (NULL),
        ("failed creating CMBlockBuffer"));
    return NULL;
  }

  /* create a sample buffer */
  if (GST_BUFFER_DURATION_IS_VALID (buf))
    sample_timing.duration = CMTimeMake (GST_BUFFER_DURATION (buf), GST_SECOND);
  else
    sample_timing.duration = kCMTimeInvalid;

  if (GST_BUFFER_PTS_IS_VALID (buf))
    sample_timing.presentationTimeStamp =
        CMTimeMake (GST_BUFFER_PTS (buf), GST_SECOND);
  else
    sample_timing.presentationTimeStamp = kCMTimeInvalid;

  if (GST_BUFFER_DTS_IS_VALID (buf))
    sample_timing.decodeTimeStamp =
        CMTimeMake (GST_BUFFER_DTS (buf), GST_SECOND);
  else
    sample_timing.decodeTimeStamp = kCMTimeInvalid;

  time_array[0] = sample_timing;

  status =
      CMSampleBufferCreate (NULL, bbuf, TRUE, 0, 0, vtdec->format_description,
      1, 1, time_array, 0, NULL, &sbuf);
  CFRelease (bbuf);
  if (status != noErr) {
    GST_ELEMENT_ERROR (vtdec, RESOURCE, FAILED, (NULL),
        ("CMSampleBufferCreate returned %d", (int) status));
    return NULL;
  }

  return sbuf;
}

static gint
sort_frames_by_pts (gconstpointer f1, gconstpointer f2, gpointer user_data)
{
  GstVideoCodecFrame *frame1, *frame2;
  GstClockTime pts1, pts2;

  frame1 = (GstVideoCodecFrame *) f1;
  frame2 = (GstVideoCodecFrame *) f2;
  pts1 = pts2 = GST_CLOCK_TIME_NONE;
  if (frame1->output_buffer)
    pts1 = GST_BUFFER_PTS (frame1->output_buffer);
  if (frame2->output_buffer)
    pts2 = GST_BUFFER_PTS (frame2->output_buffer);

  if (!GST_CLOCK_TIME_IS_VALID (pts1) || !GST_CLOCK_TIME_IS_VALID (pts2))
    return 0;

  if (pts1 < pts2)
    return -1;
  else if (pts1 == pts2)
    return 0;
  else
    return 1;
}

static void
gst_vtdec_session_output_callback (void *decompression_output_ref_con,
    void *source_frame_ref_con, OSStatus status, VTDecodeInfoFlags info_flags,
    CVImageBufferRef image_buffer, CMTime pts, CMTime duration)
{
  GstVtdec *vtdec = (GstVtdec *) decompression_output_ref_con;
  GstVideoCodecFrame *frame = (GstVideoCodecFrame *) source_frame_ref_con;
  GstVideoCodecState *state;

  GST_LOG_OBJECT (vtdec, "got output frame %p %d and VT buffer %p", frame,
      frame->decode_frame_number, image_buffer);

  frame->output_buffer = NULL;

  if (status != noErr) {
    switch (status) {
      case kVTVideoDecoderReferenceMissingErr:
        /* ReferenceMissingErr is not critical, when it occurs the frame
         * usually has the kVTDecodeInfo_FrameDropped flag set. Log only for debugging purposes. */
        GST_DEBUG_OBJECT (vtdec, "ReferenceMissingErr when decoding frame %d",
            frame->decode_frame_number);
        break;
#if TARGET_OS_OSX
      case codecBadDataErr:    /* SW decoder on macOS uses a different code from the hardware one... */
#endif
      case kVTVideoDecoderBadDataErr:
        /* BadDataErr also shouldn't cause an error to be displayed immediately.
         * Set the error flag so the output loop will log a warning
         * and only error out if this happens too many times. */
        GST_DEBUG_OBJECT (vtdec, "BadDataErr when decoding frame %d",
            frame->decode_frame_number);
        frame->flags |= VTDEC_FRAME_FLAG_ERROR;
        break;
#if TARGET_OS_OSX
      case codecErr:
#endif
      case kVTVideoDecoderMalfunctionErr:
        GST_WARNING_OBJECT (vtdec,
            "MalfunctionError when decoding frame %d, resetting",
            frame->decode_frame_number);
        frame->flags |= VTDEC_FRAME_FLAG_ERROR;
        g_atomic_int_set (&vtdec->require_reset, TRUE);
        break;
      default:
        GST_ERROR_OBJECT (vtdec, "Error decoding frame %d: %d",
            frame->decode_frame_number, (int) status);
        frame->flags |= VTDEC_FRAME_FLAG_ERROR;
        break;
    }
  } else if (g_atomic_int_get (&vtdec->require_reset)) {
    GST_INFO_OBJECT (vtdec, "Got decoded frame while reset is scheduled");
  }

  if (image_buffer) {
    GstBuffer *buf = NULL;

    /* FIXME: use gst_video_decoder_allocate_output_buffer */
    state = gst_video_decoder_get_output_state (GST_VIDEO_DECODER (vtdec));
    if (state == NULL) {
      GST_WARNING_OBJECT (vtdec, "Output state not configured, release buffer");
      frame->flags |= VTDEC_FRAME_FLAG_SKIP;
    } else {
      buf =
          gst_core_video_buffer_new (image_buffer, &state->info,
          vtdec->texture_cache);
      gst_video_codec_state_unref (state);
      GST_BUFFER_PTS (buf) = pts.value;
      GST_BUFFER_DURATION (buf) = duration.value;
      frame->output_buffer = buf;
    }
  } else {
    if (info_flags & kVTDecodeInfo_FrameDropped) {
      GST_DEBUG_OBJECT (vtdec, "Frame %d dropped by VideoToolbox (%p)",
          frame->decode_frame_number, frame);
      frame->flags |= VTDEC_FRAME_FLAG_DROP;
    } else {
      GST_DEBUG_OBJECT (vtdec, "Decoded frame is NULL");
      frame->flags |= VTDEC_FRAME_FLAG_SKIP;
    }
  }

  g_mutex_lock (&vtdec->queue_mutex);
  gst_vec_deque_push_sorted (vtdec->reorder_queue,
      frame, sort_frames_by_pts, NULL);
  GST_LOG ("pushed frame %d, queue length %" G_GSIZE_FORMAT,
      frame->decode_frame_number,
      gst_vec_deque_get_length (vtdec->reorder_queue));
  g_cond_signal (&vtdec->queue_cond);
  g_mutex_unlock (&vtdec->queue_mutex);
}

static GstFlowReturn
gst_vtdec_drain_decoder (GstVideoDecoder * decoder, gboolean flush)
{
  GstVtdec *vtdec = GST_VTDEC (decoder);
  OSStatus vt_status;

  GST_DEBUG_OBJECT (vtdec, "drain_decoder, flushing: %d", flush);

  /* In case of EOS before the first buffer/caps */
  if (vtdec->session == NULL)
    return GST_FLOW_OK;

  /* Only early-return here if we're draining (as that needs to output frames).
   * Flushing doesn't care about errors from downstream. */
  if (!flush && vtdec->downstream_ret != GST_FLOW_OK) {
    GST_WARNING_OBJECT (vtdec, "Output loop stopped with error (%s), leaving",
        gst_flow_get_name (vtdec->downstream_ret));
    return vtdec->downstream_ret;
  }

  g_mutex_lock (&vtdec->queue_mutex);
  if (flush) {
    GST_DEBUG_OBJECT (vtdec, "setting flushing flag");
    vtdec->is_flushing = TRUE;
  } else {
    GST_DEBUG_OBJECT (vtdec, "setting draining flag");
    vtdec->is_draining = TRUE;
  }
  g_cond_signal (&vtdec->queue_cond);
  g_mutex_unlock (&vtdec->queue_mutex);

  if (!gst_vtdec_ensure_output_loop (vtdec)) {
    GST_ERROR_OBJECT (vtdec, "Output loop failed to resume");
    return GST_FLOW_ERROR;
  }

  GST_DEBUG_OBJECT (vtdec, "draining VT session");
  GST_VIDEO_DECODER_STREAM_UNLOCK (vtdec);
  vt_status = VTDecompressionSessionWaitForAsynchronousFrames (vtdec->session);
  if (vt_status != noErr) {
    GST_WARNING_OBJECT (vtdec,
        "VTDecompressionSessionWaitForAsynchronousFrames returned %d",
        (int) vt_status);
  }

  /* This will only pause after all frames are out because is_flushing/is_draining=TRUE */
  gst_vtdec_pause_output_loop (vtdec);
  GST_VIDEO_DECODER_STREAM_LOCK (vtdec);

  g_mutex_lock (&vtdec->queue_mutex);
  if (flush) {
    GST_DEBUG_OBJECT (vtdec, "clearing flushing flag");
    vtdec->is_flushing = FALSE;
  } else {
    GST_DEBUG_OBJECT (vtdec, "clearing draining flag");
    vtdec->is_draining = FALSE;
  }
  g_cond_signal (&vtdec->queue_cond);
  g_mutex_unlock (&vtdec->queue_mutex);

  GST_DEBUG_OBJECT (vtdec, "output thread returned %s",
      gst_flow_get_name (vtdec->downstream_ret));

  return vtdec->downstream_ret;
}

static int
get_dpb_max_mb_s_from_level (int level)
{
  switch (level) {
    case 10:
      /* 1b?? */
      return 396;
    case 11:
      return 900;
    case 12:
    case 13:
    case 20:
      return 2376;
    case 21:
      return 4752;
    case 22:
    case 30:
      return 8100;
    case 31:
      return 18000;
    case 32:
      return 20480;
    case 40:
    case 41:
      return 32768;
    case 42:
      return 34816;
    case 50:
      return 110400;
    case 51:
    case 52:
      return 184320;
    case 60:
    case 61:
    case 62:
      return 696320;
    default:
      return -1;
  }
}

static gboolean
gst_vtdec_compute_reorder_queue_size (GstVtdec * vtdec,
    CMVideoCodecType cm_format, GstBuffer * codec_data, int *reorder_queue_size)
{
  if (cm_format == kCMVideoCodecType_H264) {
    if (!compute_h264_reorder_queue_size (vtdec, codec_data,
            reorder_queue_size)) {
      return FALSE;
    }
  } else if (cm_format == kCMVideoCodecType_HEVC
      || cm_format == kCMVideoCodecType_HEVCWithAlpha) {
    if (!compute_hevc_reorder_queue_size (vtdec, codec_data,
            reorder_queue_size)) {
      return FALSE;
    }
  } else if (cm_format == kCMVideoCodecType_AV1) {
    *reorder_queue_size = GST_AV1_NUM_REF_FRAMES;
  } else {
    *reorder_queue_size = 0;
  }

  GST_DEBUG_OBJECT (vtdec, "Calculated reorder queue size: %d",
      *reorder_queue_size);
  return TRUE;
}

static gboolean
parse_h264_decoder_config_record (GstVtdec * vtdec, GstBuffer * codec_data,
    GstH264DecoderConfigRecord ** config)
{
  GstH264NalParser *parser;
  GstMapInfo map;
  gboolean ret = TRUE;

  if (!codec_data || !gst_buffer_map (codec_data, &map, GST_MAP_READ))
    return FALSE;

  if (map.size == 0) {
    gst_buffer_unmap (codec_data, &map);
    return FALSE;
  }

  parser = gst_h264_nal_parser_new ();
  if (gst_h264_parser_parse_decoder_config_record (parser, map.data, map.size,
          config) != GST_H264_PARSER_OK) {
    GST_WARNING_OBJECT (vtdec, "Failed to parse codec-data");
    ret = FALSE;
  }

  gst_h264_nal_parser_free (parser);
  gst_buffer_unmap (codec_data, &map);
  return ret;
}

static gboolean
get_h264_reorder_queue_size_from_sps (GstVtdec * vtdec, GstH264NalUnit * nalu,
    gint * reorder_queue_size)
{
  GstH264ParserResult result;
  GstH264SPS sps;
  gboolean has_bitstream_restriction;
  gint width_mb, height_mb;
  gint max_dpb_frames, max_dpb_size, max_dpb_mbs;

  result = gst_h264_parse_sps (nalu, &sps);
  if (result != GST_H264_PARSER_OK) {
    GST_WARNING_OBJECT (vtdec, "Failed to parse SPS, result %d", result);
    return FALSE;
  }

  max_dpb_mbs = get_dpb_max_mb_s_from_level (sps.level_idc);
  if (max_dpb_mbs == -1) {
    GST_WARNING_OBJECT (vtdec,
        "Unknown level %d in SPS, falling back to max queue size",
        sps.level_idc);
    max_dpb_frames = GST_VTDEC_REORDER_QUEUE_MAX_SIZE;
  } else {
    /* This formula is specified in sections A.3.1.h and A.3.2.f of the 2009
     * edition of the standard */
    width_mb = sps.width / 16;
    height_mb = sps.height / 16;
    max_dpb_frames = MIN (max_dpb_mbs / (width_mb * height_mb),
        GST_VTDEC_REORDER_QUEUE_MAX_SIZE);
  }

  has_bitstream_restriction = sps.vui_parameters_present_flag
      && sps.vui_parameters.bitstream_restriction_flag;
  if (has_bitstream_restriction)
    max_dpb_frames = MAX (1, sps.vui_parameters.max_dec_frame_buffering);

  /* Some non-conforming H264 streams may request a number of frames
   * larger than the calculated limit.
   * See https://chromium-review.googlesource.com/c/chromium/src/+/760276/
   */
  max_dpb_size = MAX (max_dpb_frames, sps.num_ref_frames);
  if (max_dpb_size > GST_VTDEC_REORDER_QUEUE_MAX_SIZE) {
    GST_WARNING_OBJECT (vtdec, "Too large calculated DPB size %d",
        max_dpb_size);
    max_dpb_size = GST_VTDEC_REORDER_QUEUE_MAX_SIZE;
  }

  *reorder_queue_size = max_dpb_size;
  if (sps.pic_order_cnt_type == 2) {
    *reorder_queue_size = 0;
  } else if (has_bitstream_restriction) {
    if (sps.vui_parameters.num_reorder_frames > (guint) max_dpb_size) {
      GST_WARNING_OBJECT (vtdec,
          "num_reorder_frames (%u) is larger than DPB size (%d), clamping",
          sps.vui_parameters.num_reorder_frames, max_dpb_size);
      *reorder_queue_size = max_dpb_size;
    } else {
      *reorder_queue_size = sps.vui_parameters.num_reorder_frames;
    }
  } else if (sps.constraint_set3_flag) {
    /* H.264 E.2.1: intra-only profiles imply num_reorder_frames == 0 */
    switch (sps.profile_idc) {
      case 44:
      case 86:
      case 100:
      case 110:
      case 122:
      case 244:
        *reorder_queue_size = 0;
        break;
      default:
        break;
    }
  }

  gst_h264_sps_clear (&sps);
  return TRUE;
}

static gboolean
compute_h264_reorder_queue_size (GstVtdec * vtdec,
    GstBuffer * codec_data, gint * length)
{
  GstH264DecoderConfigRecord *config = NULL;
  GstH264NalUnit *nalu;
  guint8 profile, level;
  gboolean ret = TRUE;
  gint new_length;
  guint i;

  *length = 0;

  if (vtdec->video_info.width == 0 || vtdec->video_info.height == 0)
    return FALSE;

  if (!parse_h264_decoder_config_record (vtdec, codec_data, &config))
    return FALSE;

  profile = config->profile_indication;
  level = config->level_indication;
  GST_INFO_OBJECT (vtdec, "parsed profile %d, level %d", profile, level);

  if (profile == 66) {
    /* baseline or constrained-baseline, we don't need to reorder */
    goto out;
  }

  for (i = 0; i < config->sps->len; i++) {
    nalu = &g_array_index (config->sps, GstH264NalUnit, i);

    if (nalu->type != GST_H264_NAL_SPS)
      continue;

    if (!get_h264_reorder_queue_size_from_sps (vtdec, nalu, &new_length))
      GST_WARNING_OBJECT (vtdec, "Failed to get reorder queue size from SPS");
    else
      *length = MAX (*length, new_length);
  }

out:
  gst_h264_decoder_config_record_free (config);
  return ret;
}

static gboolean
parse_h265_decoder_config_record (GstVtdec * vtdec, GstH265Parser * parser,
    GstBuffer * codec_data, GstH265DecoderConfigRecord ** config)
{
  GstMapInfo map;
  gboolean ret = TRUE;

  if (!codec_data || !gst_buffer_map (codec_data, &map, GST_MAP_READ))
    return FALSE;

  if (map.size == 0) {
    gst_buffer_unmap (codec_data, &map);
    return FALSE;
  }

  if (gst_h265_parser_parse_decoder_config_record (parser, map.data, map.size,
          config) != GST_H265_PARSER_OK) {
    GST_WARNING_OBJECT (vtdec, "Failed to parse HEVC codec-data");
    ret = FALSE;
  }

  gst_buffer_unmap (codec_data, &map);
  return ret;
}

static gboolean
compute_hevc_reorder_queue_size (GstVtdec * vtdec,
    GstBuffer * codec_data, int *length)
{
  int reorder_queue_size = 0;
  GstH265DecoderConfigRecord *config = NULL;
  GstH265Parser *parser;
  gboolean found = FALSE;
  guint i, j;

  *length = 0;

  parser = gst_h265_parser_new ();
  if (parse_h265_decoder_config_record (vtdec, parser, codec_data, &config)) {
    for (i = 0; i < config->nalu_array->len; i++) {
      GstH265DecoderConfigRecordNalUnitArray *array =
          &g_array_index (config->nalu_array,
          GstH265DecoderConfigRecordNalUnitArray, i);

      if (array->nal_unit_type != GST_H265_NAL_SPS)
        continue;

      for (j = 0; j < array->nalu->len; j++) {
        GstH265ParserResult result;
        GstH265NalUnit *nalu;
        GstH265SPS sps;

        nalu = &g_array_index (array->nalu, GstH265NalUnit, j);
        if (nalu->layer_id != 0)
          continue;

        result = gst_h265_parser_parse_sps (parser, nalu, &sps, TRUE);
        if (result != GST_H265_PARSER_OK) {
          /* Retry without VUI in case VUI parameters are malformed */
          result = gst_h265_parser_parse_sps (parser, nalu, &sps, FALSE);
        }
        if (result != GST_H265_PARSER_OK) {
          GST_WARNING_OBJECT (vtdec, "Failed to parse HEVC SPS, result %d",
              result);
          continue;
        }

        found = TRUE;
        reorder_queue_size = MAX (reorder_queue_size,
            sps.max_num_reorder_pics[sps.max_sub_layers_minus1]);
      }
    }

    gst_h265_decoder_config_record_free (config);
  }
  gst_h265_parser_free (parser);

  if (!found) {
    /* This value should be level dependent (table A.8)
     * but let's assume the maximum possible one for simplicity. */
    const int max_luma_ps = 35651584;
    const int max_dpb_pic_buf = 6;
    int pic_size_samples_y;

    GST_DEBUG_OBJECT (vtdec,
        "No usable HEVC SPS in codec_data, using fallback table");

    if (vtdec->video_info.width == 0 || vtdec->video_info.height == 0)
      return FALSE;

    /* A.4.2 */
    pic_size_samples_y = vtdec->video_info.width * vtdec->video_info.height;
    if (pic_size_samples_y <= (max_luma_ps >> 2))
      reorder_queue_size = max_dpb_pic_buf * 4;
    else if (pic_size_samples_y <= (max_luma_ps >> 1))
      reorder_queue_size = max_dpb_pic_buf * 2;
    else if (pic_size_samples_y <= ((3 * max_luma_ps) >> 2))
      reorder_queue_size = (max_dpb_pic_buf * 4) / 3;
    else
      reorder_queue_size = max_dpb_pic_buf;
  }

  *length = MIN (reorder_queue_size, GST_VTDEC_REORDER_QUEUE_MAX_SIZE);
  return TRUE;
}

static void
gst_vtdec_set_latency (GstVtdec * vtdec)
{
  GstClockTime frame_duration;
  GstClockTime latency;

  if (vtdec->video_info.fps_n == 0) {
    GST_INFO_OBJECT (vtdec, "Framerate not known, can't set latency");
    return;
  }

  frame_duration = gst_util_uint64_scale (GST_SECOND,
      vtdec->video_info.fps_d, vtdec->video_info.fps_n);
  latency = frame_duration * vtdec->reorder_queue_size;

  GST_INFO_OBJECT (vtdec, "setting latency frames:%d time:%" GST_TIME_FORMAT,
      vtdec->reorder_queue_size, GST_TIME_ARGS (latency));
  gst_video_decoder_set_latency (GST_VIDEO_DECODER (vtdec), latency, latency);
}

static gboolean
gst_vtdec_vp9_supported (void)
{
  gst_vtutil_register_supplemental_decoder (kCMVideoCodecType_VP9);

  return VTIsHardwareDecodeSupported (kCMVideoCodecType_VP9);
}

static gboolean
gst_vtdec_check_vp9_support (GstVtdec * vtdec)
{
  gboolean vp9_supported;

  GST_DEBUG_OBJECT (vtdec, "Checking VP9 VideoToolbox support");

  vp9_supported = gst_vtdec_vp9_supported ();

  if (vp9_supported) {
    GST_INFO_OBJECT (vtdec, "VP9 hardware decoding is supported");
  } else {
    GST_INFO_OBJECT (vtdec,
        "VP9 hardware decoding is not supported on this system");
  }

  return vp9_supported;
}

static gboolean
gst_vtdec_av1_supported (void)
{
  gst_vtutil_register_supplemental_decoder (kCMVideoCodecType_AV1);

  /* Check if hardware decode is supported for AV1 */
  return VTIsHardwareDecodeSupported (kCMVideoCodecType_AV1);
}

static gboolean
gst_vtdec_check_av1_support (GstVtdec * vtdec)
{
  gboolean av1_supported;

  GST_DEBUG_OBJECT (vtdec, "Checking AV1 VideoToolbox support");

  av1_supported = gst_vtdec_av1_supported ();

  if (av1_supported) {
    GST_INFO_OBJECT (vtdec, "AV1 hardware decoding is supported");
  } else {
    GST_INFO_OBJECT (vtdec,
        "AV1 hardware decoding is not supported on this system");
  }

  return av1_supported;
}

static gboolean
gst_vtdec_sink_query (GstVideoDecoder * decoder, GstQuery * query)
{
  if (GST_QUERY_TYPE (query) == GST_QUERY_ACCEPT_CAPS) {
    GstCaps *caps;

    gst_query_parse_accept_caps (query, &caps);
    if (gst_structure_has_name (gst_caps_get_structure (caps, 0), "image/jpeg")) {
      /* Framed JPEG sources may omit sof-marker. Intersection accepts these
       * caps while still rejecting explicitly unsupported SOF markers. Other
       * codecs retain the parent's strict template subset check. */
      return gst_pad_query_default (GST_VIDEO_DECODER_SINK_PAD (decoder),
          GST_OBJECT (decoder), query);
    }
  }

  return GST_VIDEO_DECODER_CLASS (gst_vtdec_parent_class)->sink_query (decoder,
      query);
}

static GstCaps *
gst_vtdec_getcaps (GstVideoDecoder * decoder, GstCaps * filter)
{
  static gsize av1_once = 0;
  static gsize vp9_once = 0;
  GstVtdec *vtdec = GST_VTDEC (decoder);
  GstCaps *sinkcaps, *result;

  sinkcaps =
      gst_pad_get_pad_template_caps (GST_VIDEO_DECODER_SINK_PAD (decoder));
  sinkcaps = gst_caps_make_writable (sinkcaps);

  guint n = gst_caps_get_size (sinkcaps);
  for (guint i = 0; i < n;) {
    GstStructure *s = gst_caps_get_structure (sinkcaps, i);

    if (gst_structure_has_name (s, "video/x-av1")) {
      if (g_once_init_enter (&av1_once)) {
        if (gst_vtdec_check_av1_support (vtdec))
          g_atomic_int_or (&gst_vtdec_codec_support, Av1Supported);
        g_once_init_leave (&av1_once, Av1Supported);
      }
    } else if (gst_structure_has_name (s, "video/x-vp9")) {
      if (g_once_init_enter (&vp9_once)) {
        if (gst_vtdec_check_vp9_support (vtdec))
          g_atomic_int_or (&gst_vtdec_codec_support, Vp9Supported);
        g_once_init_leave (&vp9_once, Vp9Supported);
      }
    }

    if ((gst_structure_has_name (s, "video/x-av1")
            && !(g_atomic_int_get (&gst_vtdec_codec_support) & Av1Supported))
        || (gst_structure_has_name (s, "video/x-vp9")
            && !(g_atomic_int_get (&gst_vtdec_codec_support) & Vp9Supported))) {
      gst_caps_remove_structure (sinkcaps, i);
      n--;
    } else {
      i++;
    }
  }

  result = gst_video_decoder_proxy_getcaps (decoder, sinkcaps, filter);
  gst_caps_unref (sinkcaps);

  return result;
}

static gboolean
gst_vtdec_handle_av1_sequence_header (GstVtdec * vtdec,
    GstVideoCodecFrame * frame)
{
  GstMapInfo map_info;
  GstAV1Parser *parser;
  GstAV1OBU obu;
  GstAV1ParserResult result;
  guint32 consumed = 0;
  gboolean found_sequence_header = FALSE;

  if (!gst_buffer_map (frame->input_buffer, &map_info, GST_MAP_READ)) {
    GST_ERROR_OBJECT (vtdec, "Failed to map input buffer");
    return FALSE;
  }

  GST_DEBUG_OBJECT (vtdec, "Checking for AV1 sequence header in %zu bytes",
      map_info.size);

  /* Create AV1 parser to identify and parse OBUs */
  parser = gst_av1_parser_new ();
  if (!parser) {
    GST_ERROR_OBJECT (vtdec, "Failed to create AV1 parser");
    gst_buffer_unmap (frame->input_buffer, &map_info);
    return FALSE;
  }

  /* Search for sequence header OBU */
  while (consumed < map_info.size) {
    guint32 bytes_consumed = 0;
    result = gst_av1_parser_identify_one_obu (parser, map_info.data + consumed,
        map_info.size - consumed, &obu, &bytes_consumed);

    if (result != GST_AV1_PARSER_OK) {
      if (result == GST_AV1_PARSER_NO_MORE_DATA)
        break;
      GST_DEBUG_OBJECT (vtdec, "Failed to identify OBU: %d", result);
      consumed += bytes_consumed;
      continue;
    }

    GST_DEBUG_OBJECT (vtdec, "Found OBU type %d", obu.obu_type);

    if (obu.obu_type == GST_AV1_OBU_SEQUENCE_HEADER) {
      GST_INFO_OBJECT (vtdec, "Found AV1 sequence header OBU");

      /* Store the sequence header OBU */
      if (vtdec->av1_sequence_header_obu)
        gst_buffer_unref (vtdec->av1_sequence_header_obu);

      /* Calculate the complete OBU size including header */
      gsize obu_offset = consumed;
      gsize obu_total_size = bytes_consumed;

      vtdec->av1_sequence_header_obu =
          gst_buffer_copy_region (frame->input_buffer, GST_BUFFER_COPY_MEMORY,
          obu_offset, obu_total_size);

      GST_INFO_OBJECT (vtdec, "Stored AV1 sequence header OBU (%zu bytes)",
          obu_total_size);
      found_sequence_header = TRUE;
      break;
    }

    consumed += bytes_consumed;
  }

  gst_av1_parser_free (parser);
  gst_buffer_unmap (frame->input_buffer, &map_info);

  return found_sequence_header;
}

static gboolean
gst_vtdec_av1_codec_data_has_obu (GstBuffer * codec_data)
{
  GstMapInfo map;
  gboolean ret = FALSE;
  GstAV1Parser *parser = NULL;
  GstAV1DecoderConfigRecord *config = NULL;
  GstAV1ParserResult result;

  if (!codec_data)
    return FALSE;

  if (!gst_buffer_map (codec_data, &map, GST_MAP_READ))
    return FALSE;

  parser = gst_av1_parser_new ();
  if (!parser)
    goto out;

  result =
      gst_av1_parser_parse_decoder_config_record (parser, map.data, map.size,
      &config);
  if (result != GST_AV1_PARSER_OK || !config)
    goto out;

  ret = gst_vtdec_av1_config_record_has_seq_hdr_obu (config);

out:
  g_clear_pointer (&config, gst_av1_decoder_config_record_free);
  g_clear_pointer (&parser, gst_av1_parser_free);
  gst_buffer_unmap (codec_data, &map);

  return ret;
}

static gboolean
gst_vtdec_av1_config_record_has_seq_hdr_obu (const GstAV1DecoderConfigRecord *
    config)
{
  guint i;

  if (!config || !config->config_obus)
    return FALSE;

  for (i = 0; i < config->config_obus->len; i++) {
    GstAV1OBU *obu = &g_array_index (config->config_obus, GstAV1OBU, i);

    if (obu->obu_type == GST_AV1_OBU_SEQUENCE_HEADER)
      return TRUE;
  }

  return FALSE;
}

static void
gst_vtdec_set_context (GstElement * element, GstContext * context)
{
#if defined(HAVE_GST_GL) || defined(APPLEMEDIA_MOLTENVK)
  GstVtdec *vtdec = GST_VTDEC (element);
#endif

  GST_INFO_OBJECT (element, "setting context %s",
      gst_context_get_context_type (context));
#ifdef HAVE_GST_GL
  if (!vtdec->ctxh)
    vtdec->ctxh = gst_gl_context_helper_new (element);
  gst_gl_handle_set_context (element, context,
      &vtdec->ctxh->display, &vtdec->ctxh->other_context);
#endif

#ifdef APPLEMEDIA_MOLTENVK
  gst_vulkan_handle_set_context (element, context, NULL, &vtdec->instance);
#endif

  GST_ELEMENT_CLASS (gst_vtdec_parent_class)->set_context (element, context);
}

#define DEFINE_VTDEC_TYPE(TypeName, type_name, parent_type)                   \
typedef struct G_PASTE (_, TypeName) TypeName;                                \
typedef struct G_PASTE (G_PASTE (_, TypeName), Class)                         \
    G_PASTE (TypeName, Class);                                                \
struct G_PASTE (_, TypeName)                                                  \
{                                                                             \
  GstVtdec parent;                                                            \
};                                                                            \
struct G_PASTE (G_PASTE (_, TypeName), Class)                                 \
{                                                                             \
  GstVtdecClass parent_class;                                                 \
};                                                                            \
GType G_PASTE (type_name, _get_type) (void);                                  \
static void G_PASTE (type_name, _class_init) (G_PASTE (TypeName, Class) *     \
    klass);                                                                   \
static void G_PASTE (type_name, _init) (TypeName * self);                     \
G_DEFINE_TYPE (TypeName, type_name, parent_type)

#define DEFINE_VTDEC_SUBCLASS(TypeName, type_name, codec, format, longname)   \
DEFINE_VTDEC_TYPE (TypeName, type_name, GST_TYPE_VTDEC);                      \
static void                                                                   \
G_PASTE (type_name, _class_init) (G_PASTE (TypeName, Class) * klass)          \
{                                                                             \
  gst_vtdec_configure_subclass (&klass->parent_class,                         \
      &G_PASTE (G_PASTE (gst_vtdec_, codec), _sink_template), format,         \
      longname);                                                              \
}                                                                             \
static void                                                                   \
G_PASTE (type_name, _init) (TypeName * self)                                  \
{                                                                             \
  GST_VTDEC (self)->cm_format = GST_VTDEC_GET_CLASS (self)->cm_format;        \
}

#define DEFINE_VTDEC_INHERITED_SUBCLASS(TypeName, type_name, parent_type,     \
    format, longname)                                                         \
DEFINE_VTDEC_TYPE (TypeName, type_name, parent_type);                         \
static void                                                                   \
G_PASTE (type_name, _class_init) (G_PASTE (TypeName, Class) * klass)          \
{                                                                             \
  gst_vtdec_configure_inherited_subclass (&klass->parent_class, format,       \
      longname);                                                              \
}                                                                             \
static void                                                                   \
G_PASTE (type_name, _init) (TypeName * self)                                  \
{                                                                             \
  GST_VTDEC (self)->cm_format = GST_VTDEC_GET_CLASS (self)->cm_format;        \
}

DEFINE_VTDEC_SUBCLASS (GstVtdecLegacy, gst_vtdec_legacy, legacy,
    VTDEC_CM_FORMAT_NONE, "Apple VideoToolbox decoder");

DEFINE_VTDEC_SUBCLASS (GstVtH264Dec, gst_vt_h264_dec, h264,
    kCMVideoCodecType_H264, "Apple VideoToolbox H.264 decoder");
DEFINE_VTDEC_SUBCLASS (GstVtH265Dec, gst_vt_h265_dec, h265,
    kCMVideoCodecType_HEVC, "Apple VideoToolbox H.265 decoder");
DEFINE_VTDEC_SUBCLASS (GstVtAv1Dec, gst_vt_av1_dec, av1,
    kCMVideoCodecType_AV1, "Apple VideoToolbox AV1 decoder");
DEFINE_VTDEC_SUBCLASS (GstVtMpeg2Dec, gst_vt_mpeg2_dec, mpeg2,
    kCMVideoCodecType_MPEG2Video, "Apple VideoToolbox MPEG-2 decoder");
DEFINE_VTDEC_SUBCLASS (GstVtJpegDec, gst_vt_jpeg_dec, jpeg,
    kCMVideoCodecType_JPEG, "Apple VideoToolbox JPEG decoder");
DEFINE_VTDEC_SUBCLASS (GstVtProresDec, gst_vt_prores_dec, prores,
    GST_kCMVideoCodecType_Some_AppleProRes,
    "Apple VideoToolbox ProRes decoder");
DEFINE_VTDEC_SUBCLASS (GstVtVp9Dec, gst_vt_vp9_dec, vp9,
    kCMVideoCodecType_VP9, "Apple VideoToolbox VP9 decoder");

#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
#define DEFINE_VTDEC_HW_SUBCLASS(TypeName, codec, format, longname)           \
DEFINE_VTDEC_INHERITED_SUBCLASS (TypeName, G_PASTE (G_PASTE (gst_vt_, codec), \
        _dec_hw), G_PASTE (G_PASTE (gst_vt_, codec), _dec_get_type) (),       \
    format, longname)

DEFINE_VTDEC_INHERITED_SUBCLASS (GstVtdecLegacyHw, gst_vtdec_legacy_hw,
    gst_vtdec_legacy_get_type (), VTDEC_CM_FORMAT_NONE,
    "Apple VideoToolbox decoder (hardware only)");

DEFINE_VTDEC_HW_SUBCLASS (GstVtH264DecHw, h264, kCMVideoCodecType_H264,
    "Apple VideoToolbox H.264 decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtH265DecHw, h265, kCMVideoCodecType_HEVC,
    "Apple VideoToolbox H.265 decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtAv1DecHw, av1, kCMVideoCodecType_AV1,
    "Apple VideoToolbox AV1 decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtMpeg2DecHw, mpeg2, kCMVideoCodecType_MPEG2Video,
    "Apple VideoToolbox MPEG-2 decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtJpegDecHw, jpeg, kCMVideoCodecType_JPEG,
    "Apple VideoToolbox JPEG decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtProresDecHw, prores,
    GST_kCMVideoCodecType_Some_AppleProRes,
    "Apple VideoToolbox ProRes decoder (hardware only)");
DEFINE_VTDEC_HW_SUBCLASS (GstVtVp9DecHw, vp9, kCMVideoCodecType_VP9,
    "Apple VideoToolbox VP9 decoder (hardware only)");
#endif

static void
gst_vtdec_init_once (void)
{
  static gsize init_once = 0;

  if (g_once_init_enter (&init_once)) {
    gst_applemedia_init_once ();
    GST_DEBUG_CATEGORY_INIT (gst_vtdec_debug_category, "vtdec", 0,
        "debug category for vtdec element");
    g_once_init_leave (&init_once, 1);
  }
}


static gboolean
gst_vtdec_register_vtdec (GstPlugin * plugin)
{
  gst_vtdec_init_once ();

  /* Keep the legacy catch-all element available by name for compatibility, but
   * leave autoplugging to the codec-specific elements with independent ranks. */
  return gst_element_register (plugin, "vtdec", GST_RANK_NONE,
      gst_vtdec_legacy_get_type ());
}

static GstRank
gst_vtdec_get_rank (void)
{
  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ())
    return GST_RANK_SECONDARY;

  return GST_RANK_PRIMARY;
}

#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
static gboolean
gst_vtdec_register_vtdec_hw (GstPlugin * plugin)
{
  gst_vtdec_init_once ();

  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ()) {
    /* See gst_vtdec_register_vtdec() for the compatibility rank rationale. */
    return gst_element_register (plugin, "vtdec_hw", GST_RANK_NONE,
        gst_vtdec_legacy_hw_get_type ());
  }

  return TRUE;
}
#endif

#define DEFINE_VTDEC_REGISTER(codec)                                          \
static gboolean                                                               \
G_PASTE (gst_vtdec_register_, codec) (GstPlugin * plugin)                     \
{                                                                             \
  gst_vtdec_init_once ();                                                     \
  return gst_element_register (plugin, "vt" #codec "dec",                     \
      gst_vtdec_get_rank (),                                                  \
      G_PASTE (G_PASTE (gst_vt_, codec), _dec_get_type) ());                  \
}

DEFINE_VTDEC_REGISTER (h264);
DEFINE_VTDEC_REGISTER (h265);

static gboolean
gst_vtdec_register_av1 (GstPlugin * plugin)
{
  gst_vtdec_init_once ();
  if (!gst_vtdec_av1_supported ())
    return TRUE;
  return gst_element_register (plugin, "vtav1dec", gst_vtdec_get_rank (),
      gst_vt_av1_dec_get_type ());
}

DEFINE_VTDEC_REGISTER (mpeg2);
DEFINE_VTDEC_REGISTER (jpeg);
DEFINE_VTDEC_REGISTER (prores);

static gboolean
gst_vtdec_register_vp9 (GstPlugin * plugin)
{
  gst_vtdec_init_once ();
  if (!gst_vtdec_vp9_supported ())
    return TRUE;
  return gst_element_register (plugin, "vtvp9dec", gst_vtdec_get_rank (),
      gst_vt_vp9_dec_get_type ());
}

#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
#define DEFINE_VTDEC_HW_REGISTER(codec)                                       \
static gboolean                                                               \
G_PASTE (G_PASTE (gst_vtdec_register_, codec), _hw) (GstPlugin * plugin)      \
{                                                                             \
  gst_vtdec_init_once ();                                                     \
  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ())                                 \
    return gst_element_register (plugin, "vt" G_STRINGIFY(codec) "dec_hw",    \
        GST_RANK_PRIMARY + 1,                                                 \
        G_PASTE (G_PASTE (gst_vt_, codec), _dec_hw_get_type) ());             \
  return TRUE;                                                                \
}

DEFINE_VTDEC_HW_REGISTER (h264);
DEFINE_VTDEC_HW_REGISTER (h265);
DEFINE_VTDEC_HW_REGISTER (mpeg2);
DEFINE_VTDEC_HW_REGISTER (jpeg);
DEFINE_VTDEC_HW_REGISTER (prores);

static gboolean
gst_vtdec_register_av1_hw (GstPlugin * plugin)
{
  gst_vtdec_init_once ();
  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ()) {
    if (gst_vtdec_av1_supported ())
      return gst_element_register (plugin, "vtav1dec_hw", GST_RANK_PRIMARY + 1,
          gst_vt_av1_dec_hw_get_type ());
  }
  return TRUE;
}

static gboolean
gst_vtdec_register_vp9_hw (GstPlugin * plugin)
{
  gst_vtdec_init_once ();
  if (GST_VTDEC_HW_DECODER_SPEC_AVAILABLE ()) {
    if (gst_vtdec_vp9_supported ())
      return gst_element_register (plugin, "vtvp9dec_hw", GST_RANK_PRIMARY + 1,
          gst_vt_vp9_dec_hw_get_type ());
  }
  return TRUE;
}
#endif

GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtdec, gst_vtdec_register_vtdec);
#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtdec_hw, gst_vtdec_register_vtdec_hw);
#endif
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vth264dec, gst_vtdec_register_h264);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vth265dec, gst_vtdec_register_h265);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtav1dec, gst_vtdec_register_av1);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtmpeg2dec, gst_vtdec_register_mpeg2);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtjpegdec, gst_vtdec_register_jpeg);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtproresdec, gst_vtdec_register_prores);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtvp9dec, gst_vtdec_register_vp9);
#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vth264dec_hw, gst_vtdec_register_h264_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vth265dec_hw, gst_vtdec_register_h265_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtav1dec_hw, gst_vtdec_register_av1_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtmpeg2dec_hw, gst_vtdec_register_mpeg2_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtjpegdec_hw, gst_vtdec_register_jpeg_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtproresdec_hw,
    gst_vtdec_register_prores_hw);
GST_ELEMENT_REGISTER_DEFINE_CUSTOM (vtvp9dec_hw, gst_vtdec_register_vp9_hw);
#endif

gboolean
gst_vtdec_register_elements (GstPlugin * plugin)
{
  gboolean ret = FALSE;

  ret |= GST_ELEMENT_REGISTER (vth264dec, plugin);
  ret |= GST_ELEMENT_REGISTER (vth265dec, plugin);
  ret |= GST_ELEMENT_REGISTER (vtav1dec, plugin);
  ret |= GST_ELEMENT_REGISTER (vtmpeg2dec, plugin);
  ret |= GST_ELEMENT_REGISTER (vtjpegdec, plugin);
  ret |= GST_ELEMENT_REGISTER (vtproresdec, plugin);
  ret |= GST_ELEMENT_REGISTER (vtvp9dec, plugin);
#if !TARGET_OS_WATCH && !TARGET_OS_SIMULATOR
  ret |= GST_ELEMENT_REGISTER (vth264dec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vth265dec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtav1dec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtmpeg2dec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtjpegdec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtproresdec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtvp9dec_hw, plugin);
  ret |= GST_ELEMENT_REGISTER (vtdec_hw, plugin);
#endif
  ret |= GST_ELEMENT_REGISTER (vtdec, plugin);

  return ret;
}

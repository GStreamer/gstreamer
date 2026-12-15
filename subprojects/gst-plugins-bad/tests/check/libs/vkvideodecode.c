/* GStreamer
 *
 * Copyright (C) 2023 Igalia, S.L.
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
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <gst/vulkan/vulkan.h>

#include "gst/vulkan/gstvkdecoder-private.h"
#include "gst/vulkan/gstvkvideoutils-private.h"

static GstVulkanInstance *instance;
static GstVulkanDevice *device;
static GstVulkanQueue *video_queue = NULL;
static GstVulkanQueue *graphics_queue = NULL;

static void
setup (void)
{
  instance = gst_vulkan_instance_new ();
  fail_unless (gst_vulkan_instance_open (instance, NULL));
}

static void
teardown (void)
{
  gst_clear_object (&video_queue);
  gst_clear_object (&graphics_queue);
  gst_clear_object (&device);
  gst_object_unref (instance);
}

struct QueueProps
{
  guint expected_flags;
  guint codec;
};

static gboolean
_choose_queue (GstVulkanDevice * device, GstVulkanQueue * _queue, gpointer data)
{
  guint flags =
      device->physical_device->queue_family_props[_queue->family].queueFlags;
  guint32 codec =
      device->physical_device->queue_family_ops[_queue->family].video;
  struct QueueProps *qprops = data;

  if ((flags & VK_QUEUE_TRANSFER_BIT) == VK_QUEUE_TRANSFER_BIT) {
    gst_object_replace ((GstObject **) & graphics_queue,
        GST_OBJECT_CAST (_queue));
  }

  if (((flags & qprops->expected_flags) == qprops->expected_flags)
      && ((codec & qprops->codec) == qprops->codec))
    gst_object_replace ((GstObject **) & video_queue, GST_OBJECT_CAST (_queue));


  return !(graphics_queue && video_queue);
}

static void
setup_queue (guint expected_flags, guint codec)
{
  int i;
  struct QueueProps qprops = { expected_flags, codec };

  for (i = 0; i < instance->n_physical_devices; i++) {
    device = gst_vulkan_device_new_with_index (instance, i);
    fail_unless (gst_vulkan_device_open (device, NULL));
    gst_vulkan_device_foreach_queue (device, _choose_queue, &qprops);
    if (video_queue && GST_IS_VULKAN_QUEUE (video_queue)
        && graphics_queue && GST_IS_VULKAN_QUEUE (graphics_queue))
      break;
    gst_clear_object (&device);
    gst_clear_object (&video_queue);
    gst_clear_object (&graphics_queue);
  }
}

static void
get_output_buffer (GstVulkanDecoder * dec, VkFormat vk_format,
    GstVulkanDecoderPicture * pic, int width, int height)
{
  GstBuffer *outbuf;
  VkImageUsageFlags usage =
      VK_IMAGE_USAGE_VIDEO_DECODE_DST_BIT_KHR
      | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  GstVideoFormat format = gst_vulkan_format_to_video_format (vk_format);
  GstCaps *profile_caps, *caps = gst_caps_new_simple ("video/x-raw", "format",
      G_TYPE_STRING, gst_video_format_to_string (format), "width", G_TYPE_INT,
      width, "height", G_TYPE_INT, height, NULL);
  GstBufferPool *pool;
  GstStructure *config;

  gst_caps_set_features_simple (caps,
      gst_caps_features_new_static_str (GST_CAPS_FEATURE_MEMORY_VULKAN_IMAGE,
          NULL));

  profile_caps = gst_vulkan_decoder_profile_caps (dec);
  fail_unless (profile_caps);
  fail_unless (gst_vulkan_decoder_create_dpb_pool (dec, caps));

  if (!dec->dedicated_dpb)
    usage |= VK_IMAGE_USAGE_VIDEO_DECODE_DPB_BIT_KHR;

  pool = gst_vulkan_image_buffer_pool_new (device);

  config = gst_buffer_pool_get_config (pool);

  gst_buffer_pool_config_set_params (config, caps, 1024, 1, 0);

  gst_caps_unref (caps);

  gst_vulkan_image_buffer_pool_config_set_allocation_params (config, usage,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
      VK_IMAGE_LAYOUT_VIDEO_DECODE_DST_KHR, VK_ACCESS_NONE);
  gst_vulkan_image_buffer_pool_config_set_decode_caps (config, profile_caps);

  gst_caps_unref (profile_caps);

  fail_unless (gst_buffer_pool_set_config (pool, config));
  fail_unless (gst_buffer_pool_set_active (pool, TRUE));

  fail_unless (gst_buffer_pool_acquire_buffer (pool, &outbuf, NULL) ==
      GST_FLOW_OK);

  fail_unless (gst_vulkan_decoder_picture_init (dec, pic, outbuf));

  gst_buffer_unref (outbuf);
  fail_unless (gst_buffer_pool_set_active (pool, FALSE));
  gst_object_unref (pool);
}

static void
fail_if_video_access (GstBuffer * buffer)
{
  const VkAccessFlags2 video_access =
#if defined(VK_KHR_video_decode_queue)
      VK_ACCESS_2_VIDEO_DECODE_READ_BIT_KHR |
      VK_ACCESS_2_VIDEO_DECODE_WRITE_BIT_KHR |
#endif
#if defined(VK_KHR_video_encode_queue)
      VK_ACCESS_2_VIDEO_ENCODE_READ_BIT_KHR |
      VK_ACCESS_2_VIDEO_ENCODE_WRITE_BIT_KHR |
#endif
      0;
  guint i, n_mems = gst_buffer_n_memory (buffer);

  for (i = 0; i < n_mems; i++) {
    GstMemory *mem = gst_buffer_peek_memory (buffer, i);
    GstVulkanBarrierImageInfo info = { 0, };
    GstVulkanImageMemory *img_mem;
    VkAccessFlags2 access;

    if (!gst_is_vulkan_image_memory (mem))
      continue;

    img_mem = (GstVulkanImageMemory *) mem;
    gst_vulkan_image_memory_lock (img_mem);
    gst_vulkan_image_memory_peek_barrier_unlocked (img_mem, &info);
    gst_vulkan_image_memory_unlock (img_mem);

    access = info.parent.access_flags & video_access;
    fail_unless (access == 0,
        "image memory %p retains video access flags 0x%" G_GINT64_MODIFIER "x",
        img_mem, access);

    gst_vulkan_barrier_image_info_clear (&info);
  }
}

static void
download_and_check_output_buffer (GstVulkanDecoder * dec, VkFormat vk_format,
    GstVulkanDecoderPicture * pic, int width, int height)
{
  GstVulkanOperation *exec;
  GstVulkanCommandPool *cmd_pool;
  GstBufferPool *out_pool = gst_vulkan_buffer_pool_new (dec->queue->device);
  GstStructure *config = gst_buffer_pool_get_config (out_pool);
  GstVideoFormat format = gst_vulkan_format_to_video_format (vk_format);
  GstCaps *caps = gst_caps_new_simple ("video/x-raw", "format",
      G_TYPE_STRING, gst_video_format_to_string (format), "width", G_TYPE_INT,
      width, "height", G_TYPE_INT, height, NULL);
  VkImageLayout current_layout;
  GstBuffer *rawbuf;
  GError *error = NULL;
  GstVulkanBarrierState *barriers;
  GstVideoInfo info;
  GstMapInfo mapinfo;
  guint i, n_mems, n_planes;

  fail_if_video_access (pic->out);

  gst_buffer_pool_config_set_params (config, caps, 1, 0, 0);
  gst_buffer_pool_set_config (out_pool, config);

  gst_video_info_from_caps (&info, caps);
  gst_caps_unref (caps);

  gst_buffer_pool_set_active (out_pool, TRUE);
  fail_unless (gst_buffer_pool_acquire_buffer (out_pool, &rawbuf, NULL)
      == GST_FLOW_OK);

  cmd_pool = gst_vulkan_queue_create_command_pool (graphics_queue, &error);
  fail_unless (cmd_pool);
  exec = gst_vulkan_operation_new (cmd_pool);
  gst_object_unref (cmd_pool);

  fail_unless (gst_vulkan_operation_begin (exec, &error));
  gst_vulkan_operation_add_dependency_frame (exec, pic->out,
      VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

  gst_vulkan_operation_add_frame_barrier (exec, pic->out,
      VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
      VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, NULL);
  current_layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

  barriers = gst_vulkan_operation_get_barriers (exec);
  gst_vulkan_barrier_state_pipeline_barrier (barriers, exec->cmd_buf, 0);

  n_planes = GST_VIDEO_INFO_N_PLANES (&info);
  n_mems = gst_buffer_n_memory (pic->out);

  for (i = 0; i < n_planes; i++) {
    VkBufferImageCopy region;
    GstMemory *out_mem;
    GstVulkanBufferMemory *buf_mem;
    GstVulkanImageMemory *img_mem;
    gint idx;
    const VkImageAspectFlags aspects[] = { VK_IMAGE_ASPECT_PLANE_0_BIT,
      VK_IMAGE_ASPECT_PLANE_1_BIT, VK_IMAGE_ASPECT_PLANE_2_BIT,
    };
    VkImageAspectFlags plane_aspect;

    idx = MIN (i, n_mems - 1);
    img_mem = (GstVulkanImageMemory *) gst_buffer_peek_memory (pic->out, idx);

    out_mem = gst_buffer_peek_memory (rawbuf, i);
    buf_mem = (GstVulkanBufferMemory *) out_mem;

    if (n_planes == n_mems)
      plane_aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    else
      plane_aspect = aspects[i];

    /* *INDENT-OFF* */
    region = (VkBufferImageCopy) {
      .bufferOffset = 0,
      .bufferRowLength = GST_VIDEO_INFO_COMP_WIDTH (&info, i),
      .bufferImageHeight = GST_VIDEO_INFO_COMP_HEIGHT (&info, i),
      .imageSubresource = {
        /* XXX: each plane is a buffer */
        .aspectMask = plane_aspect,
        .mipLevel = 0,
        .baseArrayLayer = 0,
        .layerCount = 1,
      },
      .imageOffset = { .x = 0, .y = 0, .z = 0, },
      .imageExtent = {
        .width = GST_VIDEO_INFO_COMP_WIDTH (&info, i),
        .height = GST_VIDEO_INFO_COMP_HEIGHT (&info, i),
        .depth = 1,
      }
    };
    /* *INDENT-ON* */

    vkCmdCopyImageToBuffer (exec->cmd_buf->cmd, img_mem->image,
        current_layout, buf_mem->buffer, 1, &region);
  }

  fail_unless (gst_vulkan_operation_end (exec, &error));

  gst_vulkan_operation_wait (exec);
  gst_object_unref (exec);

  fail_unless (gst_buffer_map (rawbuf, &mapinfo, GST_MAP_READ));

  /* Check for a blue square (NV12: Y plane then interleaved UV plane) */
  guint y_size = width * height;
  guint uv_size = width * height / 2;
  /* Y */
  for (i = 0; i < y_size; i++)
    fail_unless (mapinfo.data[i] == 0x29);
  /* UV */
  for (i = y_size; i < y_size + uv_size; i++)
    fail_unless (mapinfo.data[i] == 0xf0 && mapinfo.data[++i] == 0x6e);
  gst_buffer_unmap (rawbuf, &mapinfo);

  gst_buffer_unref (rawbuf);
  fail_unless (gst_buffer_pool_set_active (out_pool, FALSE));
  gst_object_unref (out_pool);
}

#include "vkcodecparams_h264.c"

static VkVideoDecodeH264SessionParametersAddInfoKHR h264_params = {
  .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_SESSION_PARAMETERS_ADD_INFO_KHR,
  .stdSPSCount = 1,
  .pStdSPSs = &h264_std_sps,
  .stdPPSCount = 1,
  .pStdPPSs = &h264_std_pps,
};

GST_START_TEST (test_h264_decoder)
{
  GstVulkanDecoder *dec;
  GError *err = NULL;
  VkVideoFormatPropertiesKHR format_prop;
  /* *INDENT-OFF* */
  GstVulkanVideoProfile profile = {
    .profile = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
      .pNext = &profile.usage,
      .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR,
      .chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,
      .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
      .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
    },
    .usage.decode = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR,
      .videoUsageHints = VK_VIDEO_DECODE_USAGE_DEFAULT_KHR,
      .pNext = &profile.codec,
    },
    .codec.h264dec = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR,
      .stdProfileIdc = STD_VIDEO_H264_PROFILE_IDC_MAIN,
      .pictureLayout = VK_VIDEO_DECODE_H264_PICTURE_LAYOUT_PROGRESSIVE_KHR,
    }
  };
  GstVulkanDecoderParameters create_params = { {
    .sType =
        VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_SESSION_PARAMETERS_CREATE_INFO_KHR,
    .maxStdSPSCount = h264_params.stdSPSCount,
    .maxStdPPSCount = h264_params.stdPPSCount,
    .pParametersAddInfo = &h264_params,
    } };
  /* *INDENT-ON* */
  GstVulkanVideoCapabilities video_caps;
  GstVulkanDecoderPicture pic = { NULL, };

  setup_queue (VK_QUEUE_VIDEO_DECODE_BIT_KHR,
      VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR);
  if (!video_queue) {
    GST_WARNING ("Unable to find decoding queue");
    return;
  }

  dec = gst_vulkan_decoder_new_from_queue (video_queue,
      VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR);
  if (!dec) {
    GST_WARNING ("Unable to create a vulkan decoder");
    return;
  }

  fail_unless (gst_vulkan_decoder_start (dec, &profile, &err));

  fail_unless (gst_vulkan_decoder_update_ycbcr_sampler (dec,
          VK_SAMPLER_YCBCR_RANGE_ITU_FULL, VK_CHROMA_LOCATION_COSITED_EVEN,
          VK_CHROMA_LOCATION_MIDPOINT, &err));

  fail_unless (gst_vulkan_decoder_update_video_session_parameters (dec,
          &create_params, &err));

  fail_unless (gst_vulkan_decoder_out_format (dec, &format_prop));
  fail_unless (gst_vulkan_decoder_caps (dec, &video_caps));

  get_output_buffer (dec, format_prop.format, &pic, 320, 240);

  /* get input buffer */
  fail_unless (gst_vulkan_decoder_append_slice (dec, &pic, h264_slice,
          sizeof (h264_slice), TRUE));

  /* decode */
  {
    StdVideoDecodeH264PictureInfo std_pic = {
      .flags = {
            .field_pic_flag = 0,
            .is_intra = 1,
            .IdrPicFlag = 1,
            .bottom_field_flag = 0,
            .is_reference = 1,
            .complementary_field_pair = 0,
          },
      .seq_parameter_set_id = 0,
      .pic_parameter_set_id = 0,
      .reserved1 = 0,
      .reserved2 = 0,
      .frame_num = 0,
      .idr_pic_id = 0,
      .PicOrderCnt = {0,},
    };
    StdVideoDecodeH264ReferenceInfo std_h264_ref = {
      .flags = {
            .top_field_flag = 0,
            .bottom_field_flag = 0,
            .used_for_long_term_reference = 0,
            .is_non_existing = 0,
          },
      .FrameNum = 0,
      .reserved = 0,
      .PicOrderCnt = {0,},
    };
    VkVideoDecodeH264DpbSlotInfoKHR h264_dpb_slot = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_DPB_SLOT_INFO_KHR,
      .pStdReferenceInfo = &std_h264_ref,
    };
    VkVideoDecodeH264PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .sliceCount = pic.slice_offs->len - 1,
      .pSliceOffsets = (guint32 *) pic.slice_offs->data,
    };
    VkVideoDecodeH264InlineSessionParametersInfoKHR inline_params = {
      .sType =
          VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_INLINE_SESSION_PARAMETERS_INFO_KHR,
      .pStdSPS = &h264_std_sps,
      .pStdPPS = &h264_std_pps,
    };

    /* *INDENT-OFF* */
    pic.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = (VkOffset2D) {0, 0},
      .codedExtent = (VkExtent2D) {320, 240},
      .baseArrayLayer = 0,
      .imageViewBinding = pic.img_view_ref->view,
    };
    pic.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = &h264_dpb_slot,
      .slotIndex = 0,
      .pPictureResource = &pic.pic_res,
    };
    pic.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = (VkOffset2D) {0, 0},
        .codedExtent = (VkExtent2D) {320, 240},
        .baseArrayLayer = 0,
        .imageViewBinding = pic.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic.slot,
      .referenceSlotCount = 0,
      .pReferenceSlots = pic.slots,
    };
    /* *INDENT-ON* */

    if (gst_vulkan_decoder_has_feature (dec,
            GST_VULKAN_DECODER_FEATURE_INLINE_PARAMS)) {
      vk_pic.pNext = &inline_params;
    }

    fail_unless (gst_vulkan_decoder_decode (dec, &pic, &err));
  }

  download_and_check_output_buffer (dec, format_prop.format, &pic, 320, 240);

  fail_unless (gst_vulkan_decoder_stop (dec));

  gst_vulkan_decoder_picture_release (&pic);

  gst_object_unref (dec);
}

GST_END_TEST;

GST_START_TEST (test_h264_decoder_bitstream_pool_grows)
{
  GstVulkanDecoder *dec;
  GstVulkanDecoderPicture pic = { NULL, };
  GError *err = NULL;
  /* *INDENT-OFF* */
  GstVulkanVideoProfile profile = {
    .profile = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
      .pNext = &profile.usage,
      .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR,
      .chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,
      .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
      .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
    },
    .usage.decode = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR,
      .videoUsageHints = VK_VIDEO_DECODE_USAGE_DEFAULT_KHR,
      .pNext = &profile.codec,
    },
    .codec.h264dec = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR,
      .stdProfileIdc = STD_VIDEO_H264_PROFILE_IDC_MAIN,
      .pictureLayout = VK_VIDEO_DECODE_H264_PICTURE_LAYOUT_PROGRESSIVE_KHR,
    }
  };
  /* *INDENT-ON* */
  const gsize first_size = 1536 * 1024;
  const gsize second_size = 1024 * 1024;
  guint8 *first, *second;
  GstBuffer *first_buffer;
  GstMapInfo mapinfo;

  setup_queue (VK_QUEUE_VIDEO_DECODE_BIT_KHR,
      VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR);
  if (!video_queue) {
    GST_WARNING ("Unable to find decoding queue");
    return;
  }

  dec = gst_vulkan_decoder_new_from_queue (video_queue,
      VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR);
  if (!dec) {
    GST_WARNING ("Unable to create a vulkan decoder");
    return;
  }

  fail_unless (gst_vulkan_decoder_start (dec, &profile, &err));

  first = g_malloc (first_size);
  second = g_malloc (second_size);
  memset (first, 0xa5, first_size);
  memset (second, 0x5a, second_size);

  fail_unless (gst_vulkan_decoder_append_slice (dec, &pic, first,
          first_size, FALSE));
  fail_unless (GST_IS_VULKAN_BUFFER_POOL (dec->input_buffer->pool));
  fail_unless_equals_int (g_array_index (pic.slice_offs, guint32, 1),
      first_size);
  fail_unless (gst_buffer_get_size (dec->input_buffer) >= first_size);

  first_buffer = gst_buffer_ref (dec->input_buffer);
  fail_unless (gst_vulkan_decoder_append_slice (dec, &pic, second,
          second_size, FALSE));
  fail_unless (dec->input_buffer != first_buffer);
  fail_unless (GST_IS_VULKAN_BUFFER_POOL (dec->input_buffer->pool));
  fail_unless (gst_buffer_get_size (dec->input_buffer) >=
      first_size + second_size);
  fail_unless_equals_int (g_array_index (pic.slice_offs, guint32, 2),
      first_size + second_size);

  fail_unless (gst_buffer_map (dec->input_buffer, &mapinfo, GST_MAP_READ));
  fail_unless_equals_int (mapinfo.data[0], 0xa5);
  fail_unless_equals_int (mapinfo.data[first_size - 1], 0xa5);
  fail_unless_equals_int (mapinfo.data[first_size], 0x5a);
  fail_unless_equals_int (mapinfo.data[first_size + second_size - 1], 0x5a);
  gst_buffer_unmap (dec->input_buffer, &mapinfo);

  gst_buffer_unref (first_buffer);
  g_free (first);
  g_free (second);

  gst_vulkan_decoder_picture_release (&pic);
  fail_unless (gst_vulkan_decoder_stop (dec));
  gst_object_unref (dec);
}

GST_END_TEST;

#include "vkcodecparams_h265.c"

static VkVideoDecodeH265SessionParametersAddInfoKHR h265_params = {
  .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_SESSION_PARAMETERS_ADD_INFO_KHR,
  .stdVPSCount = 1,
  .pStdVPSs = &h265_std_vps,
  .stdSPSCount = 1,
  .pStdSPSs = &h265_std_sps,
  .stdPPSCount = 1,
  .pStdPPSs = &h265_std_pps,
};

GST_START_TEST (test_h265_decoder)
{
  GstVulkanDecoder *dec;
  GError *err = NULL;
  VkVideoFormatPropertiesKHR format_prop;
  /* *INDENT-OFF* */
  GstVulkanVideoProfile profile = {
    .profile = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
      .pNext = &profile.usage,
      .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H265_BIT_KHR,
      .chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,
      .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
      .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
    },
    .usage.decode = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR,
      .videoUsageHints = VK_VIDEO_DECODE_USAGE_DEFAULT_KHR,
      .pNext = &profile.codec,
    },
    .codec.h265dec = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_PROFILE_INFO_KHR,
      .stdProfileIdc = STD_VIDEO_H265_PROFILE_IDC_MAIN,
    }
  };
  GstVulkanDecoderParameters create_params = {
    .h265 = {
      .sType =
          VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_SESSION_PARAMETERS_CREATE_INFO_KHR,
      .maxStdVPSCount = h265_params.stdVPSCount,
      .maxStdSPSCount = h265_params.stdSPSCount,
      .maxStdPPSCount = h265_params.stdPPSCount,
      .pParametersAddInfo = &h265_params,
    }
  };
  /* *INDENT-ON* */
  GstVulkanVideoCapabilities video_caps;
  GstVulkanDecoderPicture pic = { NULL, };

  setup_queue (VK_QUEUE_VIDEO_DECODE_BIT_KHR,
      VK_VIDEO_CODEC_OPERATION_DECODE_H265_BIT_KHR);
  if (!video_queue) {
    GST_WARNING ("Unable to find decoding queue");
    return;
  }

  dec = gst_vulkan_decoder_new_from_queue (video_queue,
      VK_VIDEO_CODEC_OPERATION_DECODE_H265_BIT_KHR);
  if (!dec) {
    GST_WARNING ("Unable to create a vulkan decoder");
    return;
  }

  fail_unless (gst_vulkan_decoder_start (dec, &profile, &err));

  fail_unless (gst_vulkan_decoder_update_ycbcr_sampler (dec,
          VK_SAMPLER_YCBCR_RANGE_ITU_FULL, VK_CHROMA_LOCATION_COSITED_EVEN,
          VK_CHROMA_LOCATION_MIDPOINT, &err));

  fail_unless (gst_vulkan_decoder_update_video_session_parameters (dec,
          &create_params, &err));

  fail_unless (gst_vulkan_decoder_out_format (dec, &format_prop));
  fail_unless (gst_vulkan_decoder_caps (dec, &video_caps));

  get_output_buffer (dec, format_prop.format, &pic, 320, 240);

  /* get input buffer */
  fail_unless (gst_vulkan_decoder_append_slice (dec, &pic, h265_slice,
          sizeof (h265_slice), TRUE));

  /* decode */
  {
    StdVideoDecodeH265PictureInfo std_pic = {
      .flags = {
            .IrapPicFlag = 1,
            .IdrPicFlag = 1,
            .IsReference = 1,
            .short_term_ref_pic_set_sps_flag = 0,
          },
      .sps_video_parameter_set_id = 0,
      .pps_seq_parameter_set_id = 0,
      .pps_pic_parameter_set_id = 0,
      .NumDeltaPocsOfRefRpsIdx = 0,
      .PicOrderCntVal = 0,
      .NumBitsForSTRefPicSetInSlice = 0,
      .RefPicSetStCurrBefore =
          {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,},
      .RefPicSetStCurrAfter = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,},
      .RefPicSetLtCurr = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,},
    };
    StdVideoDecodeH265ReferenceInfo std_h265_ref = {
      .flags = {
            .used_for_long_term_reference = 0,
            .unused_for_reference = 0,
          },
      .PicOrderCntVal = 0,
    };
    VkVideoDecodeH265DpbSlotInfoKHR h265_dpb_slot = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_DPB_SLOT_INFO_KHR,
      .pStdReferenceInfo = &std_h265_ref,
    };
    VkVideoDecodeH265PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .sliceSegmentCount = pic.slice_offs->len - 1,
      .pSliceSegmentOffsets = (guint32 *) pic.slice_offs->data,
    };
    VkVideoDecodeH265InlineSessionParametersInfoKHR inline_params = {
      .sType =
          VK_STRUCTURE_TYPE_VIDEO_DECODE_H265_INLINE_SESSION_PARAMETERS_INFO_KHR,
      .pStdSPS = &h265_std_sps,
      .pStdPPS = &h265_std_pps,
      .pStdVPS = &h265_std_vps,
    };

    /* *INDENT-OFF* */
    pic.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = (VkOffset2D) {0, 0},
      .codedExtent = (VkExtent2D) {320, 240},
      .baseArrayLayer = 0,
      .imageViewBinding = pic.img_view_ref->view,
    };
    pic.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = &h265_dpb_slot,
      .slotIndex = 0,
      .pPictureResource = &pic.pic_res,
    };
    pic.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = (VkOffset2D) {0, 0},
        .codedExtent = (VkExtent2D) {320, 240},
        .baseArrayLayer = 0,
        .imageViewBinding = pic.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic.slot,
      .referenceSlotCount = 0,
      .pReferenceSlots = pic.slots,
    };
    /* *INDENT-ON* */

    if (gst_vulkan_decoder_has_feature (dec,
            GST_VULKAN_DECODER_FEATURE_INLINE_PARAMS)) {
      vk_pic.pNext = &inline_params;
    }

    fail_unless (gst_vulkan_decoder_decode (dec, &pic, &err));
  }

  download_and_check_output_buffer (dec, format_prop.format, &pic, 320, 240);

  fail_unless (gst_vulkan_decoder_stop (dec));

  gst_vulkan_decoder_picture_release (&pic);

  gst_object_unref (dec);
}

GST_END_TEST;


#include "vkcodecparams_vp9.c"

GST_START_TEST (test_vp9_decoder)
{
  GstVulkanDecoder *dec;
  GError *err = NULL;
  VkVideoFormatPropertiesKHR format_prop;
  /* *INDENT-OFF* */
  GstVulkanVideoProfile profile = {
    .profile = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
      .pNext = &profile.usage,
      .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_VP9_BIT_KHR,
      .chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,
      .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
      .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
    },
    .usage.decode = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR,
      .videoUsageHints = VK_VIDEO_DECODE_USAGE_DEFAULT_KHR,
      .pNext = &profile.codec,
    },
    .codec.vp9dec = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_VP9_PROFILE_INFO_KHR,
      .stdProfile = STD_VIDEO_VP9_PROFILE_0,
    }
  };

  /* *INDENT-ON* */
  GstVulkanVideoCapabilities video_caps;
  GstVulkanDecoderPicture pic1, pic2 = { NULL, };
  /* *INDENT-OFF* */
  StdVideoVP9ColorConfig colorConfig = {
    .flags = {
      .color_range = 0,
    },
    .BitDepth = 8,
    .color_space = STD_VIDEO_VP9_COLOR_SPACE_BT_601,
    .subsampling_x = 1,
    .subsampling_y = 1,
  };
  StdVideoVP9LoopFilter loopFilter = {
    .flags = {
      .loop_filter_delta_enabled = 1,
      .loop_filter_delta_update = 1,
    },
    .loop_filter_level = 0,
    .loop_filter_sharpness = 0,
    .update_ref_delta = 13,
    .loop_filter_ref_deltas = {1, 0, -1, -1},
    .update_mode_delta = 0,
    .loop_filter_mode_deltas = {0, 0},
  };

  /* *INDENT-ON* */

  setup_queue (VK_QUEUE_VIDEO_DECODE_BIT_KHR,
      VK_VIDEO_CODEC_OPERATION_DECODE_VP9_BIT_KHR);
  if (!video_queue) {
    GST_WARNING ("Unable to find decoding queue");
    return;
  }

  dec = gst_vulkan_decoder_new_from_queue (video_queue,
      VK_VIDEO_CODEC_OPERATION_DECODE_VP9_BIT_KHR);
  if (!dec) {
    GST_WARNING ("Unable to create a vulkan decoder");
    return;
  }

  fail_unless (gst_vulkan_decoder_start (dec, &profile, &err));

  fail_unless (gst_vulkan_decoder_update_ycbcr_sampler (dec,
          VK_SAMPLER_YCBCR_RANGE_ITU_FULL, VK_CHROMA_LOCATION_COSITED_EVEN,
          VK_CHROMA_LOCATION_MIDPOINT, &err));


  fail_unless (gst_vulkan_decoder_out_format (dec, &format_prop));
  fail_unless (gst_vulkan_decoder_caps (dec, &video_caps));

  /* decode pic1 */
  {
    /* setup the vulkan picture */
    /* *INDENT-OFF* */
    StdVideoDecodeVP9PictureInfo std_pic = {
      .flags = {
        .error_resilient_mode = 0,
        .intra_only = 0,
        .allow_high_precision_mv = 0,
        .refresh_frame_context = 1,
        .frame_parallel_decoding_mode = 1,
        .segmentation_enabled = 0,
        .show_frame = 1,
        .UsePrevFrameMvs = 0,
      },
      .profile = STD_VIDEO_VP9_PROFILE_0,
      .frame_type = STD_VIDEO_VP9_FRAME_TYPE_KEY,
      .frame_context_idx = 0,
      .reset_frame_context = 0,
      .refresh_frame_flags = 0xff,
      .ref_frame_sign_bias_mask = 0,
      .interpolation_filter = STD_VIDEO_VP9_INTERPOLATION_FILTER_EIGHTTAP,
      .base_q_idx = 33,
      .delta_q_y_dc = 0,
      .delta_q_uv_dc = 0,
      .delta_q_uv_ac = 0,
      .tile_cols_log2 = 0,
      .tile_rows_log2 = 0,
      .pColorConfig = &colorConfig,
      .pLoopFilter = &loopFilter,
      .pSegmentation = NULL,
    };

    VkVideoDecodeVP9PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_VP9_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .referenceNameSlotIndices = {-1, -1, -1},
      .uncompressedHeaderOffset = 0,
      .compressedHeaderOffset = 18,
      .tilesOffset = 23,
    };
    /* *INDENT-ON* */

    get_output_buffer (dec, format_prop.format, &pic1, 320, 240);
    /* get input buffer */
    fail_unless (gst_vulkan_decoder_append_slice (dec, &pic1, vp9_obu,
            sizeof (vp9_obu), FALSE));

    /* *INDENT-OFF* */
    pic1.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = (VkOffset2D) {0, 0},
      .codedExtent = (VkExtent2D) {320, 240},
      .baseArrayLayer = 0,
      .imageViewBinding = pic1.img_view_ref->view,
    };
    pic1.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = NULL,
      .slotIndex = 0,
      .pPictureResource = &pic1.pic_res,
    };
    pic1.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = (VkOffset2D) {0, 0},
        .codedExtent = (VkExtent2D) {320, 240},
        .baseArrayLayer = 0,
        .imageViewBinding = pic1.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic1.slot,
      .referenceSlotCount = 0,
      .pReferenceSlots = pic1.slots,
    };
    /* *INDENT-ON* */
    fail_unless (gst_vulkan_decoder_decode (dec, &pic1, &err));
    download_and_check_output_buffer (dec, format_prop.format, &pic1, 320, 240);
  }


  /* decode pic2 */
  {
    /* setup the vulkan picture */
    /* *INDENT-OFF* */
    StdVideoDecodeVP9PictureInfo std_pic = {
       /* *INDENT-OFF* */
      .flags = {
        .error_resilient_mode = 0,
        .intra_only = 0,
        .allow_high_precision_mv = 0,
        .refresh_frame_context = 1,
        .frame_parallel_decoding_mode = 1,
        .segmentation_enabled = 0,
        .show_frame = 1,
        .UsePrevFrameMvs = 0,
      },
      .profile = STD_VIDEO_VP9_PROFILE_0,
      .frame_type = STD_VIDEO_VP9_FRAME_TYPE_NON_KEY,
      .frame_context_idx = 0,
      .reset_frame_context = 0,
      .refresh_frame_flags = 0xff,
      .ref_frame_sign_bias_mask = 0,
      .interpolation_filter = STD_VIDEO_VP9_INTERPOLATION_FILTER_EIGHTTAP,
      .base_q_idx = 33,
      .delta_q_y_dc = 0,
      .delta_q_uv_dc = 0,
      .delta_q_uv_ac = 0,
      .tile_cols_log2 = 0,
      .tile_rows_log2 = 0,
      .pColorConfig = &colorConfig,
      .pLoopFilter = &loopFilter,
      .pSegmentation = NULL,
    };

    VkVideoDecodeVP9PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_VP9_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .referenceNameSlotIndices = {0, 0, 0},
      .uncompressedHeaderOffset = 0,
      .compressedHeaderOffset = 10,
      .tilesOffset = 14,
    };
    /* *INDENT-ON* */

    get_output_buffer (dec, format_prop.format, &pic2, 320, 240);
    /* get input buffer */
    fail_unless (gst_vulkan_decoder_append_slice (dec, &pic2, vp9_obu_2,
            sizeof (vp9_obu_2), FALSE));

    /* *INDENT-OFF* */
    pic2.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = {0, 0},
      .codedExtent = {320, 240},
      .baseArrayLayer = 0,
      .imageViewBinding = pic2.img_view_ref->view,
    };

    pic2.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = NULL,
      .slotIndex = 1,
      .pPictureResource = &pic2.pic_res,
    };
    /* *INDENT-ON* */

    /* setup the reference for pic2 */
    pic2.slots[0] = pic1.slot;
    pic2.refs[0] = &pic1;

    /* *INDENT-OFF* */
    pic2.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = {0, 0},
        .codedExtent = {320, 240},
        .baseArrayLayer = 0,
        .imageViewBinding = pic2.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic2.slot,
      .referenceSlotCount = 1,
      .pReferenceSlots = pic2.slots,
    };
    /* *INDENT-ON* */

    fail_unless (gst_vulkan_decoder_decode (dec, &pic2, &err));

    /* The reference picture got video access again while decoding pic2, it
     * must be released before being pushed downstream. */
    fail_if_video_access (pic1.out);
    fail_if_video_access (pic2.out);

    download_and_check_output_buffer (dec, format_prop.format, &pic2, 320, 240);
  }

  fail_unless (gst_vulkan_decoder_stop (dec));

  gst_vulkan_decoder_picture_release (&pic1);
  gst_vulkan_decoder_picture_release (&pic2);

  gst_object_unref (dec);
}

GST_END_TEST;

#include "vkcodecparams_av1.c"

GST_START_TEST (test_av1_decoder)
{
  GstVulkanDecoder *dec;
  GError *err = NULL;
  VkVideoFormatPropertiesKHR format_prop;
  /* *INDENT-OFF* */
  GstVulkanVideoProfile profile = {
    .profile = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
      .pNext = &profile.usage,
      .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_AV1_BIT_KHR,
      .chromaSubsampling = VK_VIDEO_CHROMA_SUBSAMPLING_420_BIT_KHR,
      .chromaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
      .lumaBitDepth = VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR,
    },
    .usage.decode = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_USAGE_INFO_KHR,
      .videoUsageHints = VK_VIDEO_DECODE_USAGE_DEFAULT_KHR,
      .pNext = &profile.codec,
    },
    .codec.av1dec = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_PROFILE_INFO_KHR,
      .stdProfile = STD_VIDEO_AV1_PROFILE_MAIN,
      .filmGrainSupport = VK_FALSE,
    }
  };

  GstVulkanDecoderParameters create_params = {
    .av1 = {
          .sType =
          VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_SESSION_PARAMETERS_CREATE_INFO_KHR,
          .pStdSequenceHeader = &av1_std_sequence,
        }
  };

  /* *INDENT-ON* */
  GstVulkanVideoCapabilities video_caps;
  GstVulkanDecoderPicture pic1 = { NULL, }, pic2 = { NULL, };

  setup_queue (VK_QUEUE_VIDEO_DECODE_BIT_KHR,
      VK_VIDEO_CODEC_OPERATION_DECODE_AV1_BIT_KHR);
  if (!video_queue) {
    GST_WARNING ("Unable to find decoding queue");
    return;
  }

  dec = gst_vulkan_decoder_new_from_queue (video_queue,
      VK_VIDEO_CODEC_OPERATION_DECODE_AV1_BIT_KHR);
  if (!dec) {
    GST_WARNING ("Unable to create a vulkan decoder");
    return;
  }

  fail_unless (gst_vulkan_decoder_start (dec, &profile, &err));

  fail_unless (gst_vulkan_decoder_update_ycbcr_sampler (dec,
          VK_SAMPLER_YCBCR_RANGE_ITU_FULL, VK_CHROMA_LOCATION_COSITED_EVEN,
          VK_CHROMA_LOCATION_MIDPOINT, &err));

  fail_unless (gst_vulkan_decoder_update_video_session_parameters (dec,
          &create_params, &err));

  fail_unless (gst_vulkan_decoder_out_format (dec, &format_prop));
  fail_unless (gst_vulkan_decoder_caps (dec, &video_caps));
  VkVideoDecodeAV1InlineSessionParametersInfoKHR inline_params = {
    .sType =
        VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_INLINE_SESSION_PARAMETERS_INFO_KHR,
    .pStdSequenceHeader = &av1_std_sequence,
  };

  /* AV1 auxiliary structures for pic1 */
  /* *INDENT-OFF* */
  StdVideoAV1TileInfo tile_info = {
    .flags = {
      .uniform_tile_spacing_flag = 1,
      .reserved = 0
    },
    .TileCols = 1,
    .TileRows = 1,
    .context_update_tile_id = 0,
    .tile_size_bytes_minus_1 = 0,
    .reserved1 = { 0, 0, 0, 0, 0, 0, 0 },
    .pMiColStarts = (uint16_t[]) { 0 },
    .pMiRowStarts = (uint16_t[]) { 0 },
    .pWidthInSbsMinus1 = (uint16_t[]) { 2 },
    .pHeightInSbsMinus1 = (uint16_t[]) { 1 },
  };

  StdVideoAV1Quantization quantization;
  memset (&quantization, 0, sizeof (quantization));

  StdVideoAV1Segmentation segmentation;
  memset (&segmentation, 0, sizeof (segmentation));

  StdVideoAV1LoopFilter loop_filter = {
    .flags = {
      .loop_filter_delta_enabled = 1,
      .loop_filter_delta_update = 0,
      .reserved = 0
    },
    .loop_filter_level = { 0, 0, 0, 0 },
    .loop_filter_sharpness = 0,
    .update_ref_delta = 0,
    .loop_filter_ref_deltas = { 1, 0, 0, 0, -1, 0, -1, -1 },
    .update_mode_delta = 0,
    .loop_filter_mode_deltas = { 0, 0 },
  };

  StdVideoAV1CDEF cdef;
  memset (&cdef, 0, sizeof (cdef));

  StdVideoAV1LoopRestoration loop_restoration = {
    .FrameRestorationType = {
      STD_VIDEO_AV1_FRAME_RESTORATION_TYPE_NONE,
      STD_VIDEO_AV1_FRAME_RESTORATION_TYPE_NONE,
      STD_VIDEO_AV1_FRAME_RESTORATION_TYPE_NONE
    },
    .LoopRestorationSize = { 3, 3, 3 },
  };

  StdVideoAV1GlobalMotion global_motion;
  memset (&global_motion, 0, sizeof (global_motion));

  for (int i = 1; i < 8; i++) {
    global_motion.gm_params[i][2] = 65536;
    global_motion.gm_params[i][5] = 65536;
  }

  StdVideoAV1FilmGrain film_grain;
  memset (&film_grain, 0, sizeof (film_grain));

  /* Reference info for pic1 - declared at function scope so it remains valid
   * when pic1.slot is used as a reference for pic2 */
  StdVideoDecodeAV1ReferenceInfo stdav1_ref_pic1 = {
    .flags = {
      .disable_frame_end_update_cdf = 0,
      .segmentation_enabled = 0,
    },
    .frame_type = STD_VIDEO_AV1_FRAME_TYPE_KEY,
    .RefFrameSignBias = 255,
    .OrderHint = 0,
  };
  VkVideoDecodeAV1DpbSlotInfoKHR av1_dpb_slot_pic1 = {
    .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_DPB_SLOT_INFO_KHR,
    .pStdReferenceInfo = &stdav1_ref_pic1,
  };
  /* *INDENT-ON* */

  /* decode pic1 */
  {
    get_output_buffer (dec, format_prop.format, &pic1, AV1_FRAME_WIDTH,
        AV1_FRAME_HEIGHT);

    /* get input buffer */
    fail_unless (gst_vulkan_decoder_append_slice (dec, &pic1, av1_obu,
            sizeof (av1_obu), FALSE));

    /* setup the vulkan picture */
    /* *INDENT-OFF* */
    StdVideoDecodeAV1PictureInfo std_pic = {
      .flags = {
        .error_resilient_mode = 1,
        .disable_cdf_update = 0,
        .use_superres = 0,
        .render_and_frame_size_different = 0,
        .allow_screen_content_tools = 0,
        .is_filter_switchable = 0,
        .force_integer_mv = 1,
        .frame_size_override_flag = 0,
        .buffer_removal_time_present_flag = 0,
        .allow_intrabc = 0,
        .frame_refs_short_signaling = 0,
        .allow_high_precision_mv = 0,
        .is_motion_mode_switchable = 0,
        .use_ref_frame_mvs = 0,
        .disable_frame_end_update_cdf = 0,
        .allow_warped_motion = 0,
        .reduced_tx_set = 0,
        .reference_select = 0,
        .skip_mode_present = 0,
        .delta_q_present = 0,
        .delta_lf_present = 0,
        .delta_lf_multi = 0,
        .segmentation_enabled = 0,
        .segmentation_update_map = 0,
        .segmentation_temporal_update = 0,
        .segmentation_update_data = 0,
        .UsesLr = 0,
        .usesChromaLr = 0,
        .apply_grain = 0,
        .reserved = 0
      },
      .frame_type = STD_VIDEO_AV1_FRAME_TYPE_KEY,
      .current_frame_id = 10537,
      .OrderHint = 0,
      .primary_ref_frame = 7,
      .refresh_frame_flags = 255,
      .reserved1 = 0,
      .interpolation_filter = STD_VIDEO_AV1_INTERPOLATION_FILTER_EIGHTTAP,
      .TxMode = STD_VIDEO_AV1_TX_MODE_ONLY_4X4,
      .delta_q_res = 0,
      .delta_lf_res = 0,
      .SkipModeFrame = { 0, 0 },
      .coded_denom = 0,
      .reserved2 = { 0, 0, 0 },
      .OrderHints = { 0, 0, 0, 0, 0, 0, 0, 0 },
      .expectedFrameId = { 0, 0, 0, 0, 0, 0, 0, 0 },
      .pTileInfo = &tile_info,
      .pQuantization = &quantization,
      .pSegmentation = &segmentation,
      .pLoopFilter = &loop_filter,
      .pCDEF = &cdef,
      .pLoopRestoration = &loop_restoration,
      .pGlobalMotion = &global_motion,
      .pFilmGrain = &film_grain,
    };

    /* av1_obu layout: [0-17] sequence header, [18-23] frame header, [24-50] tile data */
    VkVideoDecodeAV1PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .referenceNameSlotIndices = {-1, -1, -1, -1, -1, -1, -1},
      .frameHeaderOffset = 18,
      .tileCount = 1,
      .pTileOffsets = (guint32[]) { 24 },
      .pTileSizes = (guint32[]) { 27 },
    };

    pic1.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = (VkOffset2D) {0, 0},
      .codedExtent = (VkExtent2D) {AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT},
      .baseArrayLayer = 0,
      .imageViewBinding = pic1.img_view_ref->view,
    };

    pic1.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = &av1_dpb_slot_pic1,
      .slotIndex = 0,
      .pPictureResource = &pic1.pic_res,
    };
    pic1.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = (VkOffset2D) {0, 0},
        .codedExtent = (VkExtent2D) {AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT},
        .baseArrayLayer = 0,
        .imageViewBinding = pic1.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic1.slot,
      .referenceSlotCount = 0,
      .pReferenceSlots = pic1.slots,
    };
    /* *INDENT-ON* */

    if (gst_vulkan_decoder_has_feature (dec,
            GST_VULKAN_DECODER_FEATURE_INLINE_PARAMS))
      vk_pic.pNext = &inline_params;

    fail_unless (gst_vulkan_decoder_decode (dec, &pic1, &err));
    download_and_check_output_buffer (dec, format_prop.format, &pic1,
        AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT);
  }

  /* decode pic2 */
  {
    get_output_buffer (dec, format_prop.format, &pic2, AV1_FRAME_WIDTH,
        AV1_FRAME_HEIGHT);

    /* get input buffer */
    fail_unless (gst_vulkan_decoder_append_slice (dec, &pic2, av1_obu_2,
            sizeof (av1_obu_2), FALSE));

    /* setup the vulkan picture */
    /* *INDENT-OFF* */
    StdVideoDecodeAV1PictureInfo std_pic = {
      .flags = {
        .error_resilient_mode = 0,
        .disable_cdf_update = 0,
        .use_superres = 0,
        .render_and_frame_size_different = 0,
        .allow_screen_content_tools = 0,
        .is_filter_switchable = 0,
        .force_integer_mv = 0,
        .frame_size_override_flag = 0,
        .buffer_removal_time_present_flag = 0,
        .allow_intrabc = 0,
        .frame_refs_short_signaling = 0,
        .allow_high_precision_mv = 1,
        .is_motion_mode_switchable = 1,
        .use_ref_frame_mvs = 0,
        .disable_frame_end_update_cdf = 0,
        .allow_warped_motion = 0,
        .reduced_tx_set = 0,
        .reference_select = 0,
        .skip_mode_present = 0,
        .delta_q_present = 0,
        .delta_lf_present = 0,
        .delta_lf_multi = 0,
        .segmentation_enabled = 0,
        .segmentation_update_map = 0,
        .segmentation_temporal_update = 0,
        .segmentation_update_data = 0,
        .UsesLr = 0,
        .usesChromaLr = 0,
        .apply_grain = 0,
        .reserved = 0
      },
      .frame_type = STD_VIDEO_AV1_FRAME_TYPE_INTER,
      .current_frame_id = 10538,
      .OrderHint = 1,
      .primary_ref_frame = 7,
      .refresh_frame_flags = 2,
      .reserved1 = 0,
      .interpolation_filter = STD_VIDEO_AV1_INTERPOLATION_FILTER_EIGHTTAP,
      .TxMode = STD_VIDEO_AV1_TX_MODE_ONLY_4X4,
      .delta_q_res = 0,
      .delta_lf_res = 0,
      .SkipModeFrame = { 0, 0 },
      .coded_denom = 0,
      .reserved2 = { 0, 0, 0 },
      .OrderHints = { 0, 0, 0, 0, 0, 0, 0, 0 },
      .expectedFrameId = { 0, 0, 0, 0, 0, 0, 0, 0 },
      .pTileInfo = &tile_info,
      .pQuantization = &quantization,
      .pSegmentation = &segmentation,
      .pLoopFilter = &loop_filter,
      .pCDEF = &cdef,
      .pLoopRestoration = &loop_restoration,
      .pGlobalMotion = &global_motion,
      .pFilmGrain = &film_grain,
    };

    /* av1_obu_2 layout: [0-3] temporal delimiter, [4-34] frame header, [35-40] tile data */
    VkVideoDecodeAV1PictureInfoKHR vk_pic = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_PICTURE_INFO_KHR,
      .pStdPictureInfo = &std_pic,
      .referenceNameSlotIndices = {0, 0, 0, 0, 0, 0, 0},
      .frameHeaderOffset = 4,
      .tileCount = 1,
      .pTileOffsets = (guint32[]) { 35 },
      .pTileSizes = (guint32[]) { 6 },
    };
    /* *INDENT-ON* */

    /* *INDENT-OFF* */
    pic2.pic_res = (VkVideoPictureResourceInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
      .codedOffset = {0, 0},
      .codedExtent = {AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT},
      .baseArrayLayer = 0,
      .imageViewBinding = pic2.img_view_ref->view,
    };
    StdVideoDecodeAV1ReferenceInfo stdav1_ref = {
      .flags = {
        .disable_frame_end_update_cdf = 0,
        .segmentation_enabled = 0,
      },
      .frame_type = STD_VIDEO_AV1_FRAME_TYPE_INTER,
      .RefFrameSignBias = 255,
      .OrderHint = 1,
    };
    VkVideoDecodeAV1DpbSlotInfoKHR av1_dpb_slot = {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_AV1_DPB_SLOT_INFO_KHR,
      .pStdReferenceInfo = &stdav1_ref,
    };

    pic2.slot = (VkVideoReferenceSlotInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR,
      .pNext = &av1_dpb_slot,
      .slotIndex = 1,
      .pPictureResource = &pic2.pic_res,
    };
    /* *INDENT-ON* */

    /* setup the reference for pic2 */
    pic2.slots[0] = pic1.slot;
    pic2.refs[0] = &pic1;

    /* *INDENT-OFF* */
    pic2.decode_info = (VkVideoDecodeInfoKHR) {
      .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
      .pNext = &vk_pic,
      .flags = 0,
      .srcBufferOffset = 0,
      .dstPictureResource = {
        .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
        .codedOffset = {0, 0},
        .codedExtent = {AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT},
        .baseArrayLayer = 0,
        .imageViewBinding = pic2.img_view_out->view,
      },
      .pSetupReferenceSlot = &pic2.slot,
      .referenceSlotCount = 1,
      .pReferenceSlots = pic2.slots,
    };
    /* *INDENT-ON* */

    if (gst_vulkan_decoder_has_feature (dec,
            GST_VULKAN_DECODER_FEATURE_INLINE_PARAMS))
      vk_pic.pNext = &inline_params;

    fail_unless (gst_vulkan_decoder_decode (dec, &pic2, &err));
    download_and_check_output_buffer (dec, format_prop.format, &pic2,
        AV1_FRAME_WIDTH, AV1_FRAME_HEIGHT);
  }

  fail_unless (gst_vulkan_decoder_stop (dec));

  gst_vulkan_decoder_picture_release (&pic1);
  gst_vulkan_decoder_picture_release (&pic2);

  gst_object_unref (dec);
}

GST_END_TEST;


static Suite *
vkvideo_suite (void)
{
  Suite *s = suite_create ("vkvideo");
  TCase *tc_basic = tcase_create ("general");
  gboolean have_instance;

  suite_add_tcase (s, tc_basic);
  tcase_add_checked_fixture (tc_basic, setup, teardown);

  /* FIXME: CI doesn't have a software vulkan video decoder (and none exists currently) */
  instance = gst_vulkan_instance_new ();
  have_instance = gst_vulkan_instance_open (instance, NULL);
  gst_object_unref (instance);
  if (have_instance) {
    tcase_add_test (tc_basic, test_h264_decoder);
    tcase_add_test (tc_basic, test_h264_decoder_bitstream_pool_grows);
    tcase_add_test (tc_basic, test_h265_decoder);
    tcase_add_test (tc_basic, test_vp9_decoder);
    tcase_add_test (tc_basic, test_av1_decoder);
  }

  return s;
}

#ifdef __APPLE__
GST_CHECK_MAIN_NOFORK (vkvideo);
#else
GST_CHECK_MAIN (vkvideo);
#endif

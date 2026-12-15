/* GStreamer
 *
 * Copyright (C) 2026 Igalia, S.L.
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

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <gst/vulkan/vulkan.h>

#if GST_VULKAN_HAVE_VIDEO_EXTENSIONS
#include "gst/vulkan/gstvkvideoutils-private.h"
#include "gst/vulkan/gstvkvideo-private.h"
#endif

static GstVulkanInstance *instance;
static GstVulkanDevice *device;

static void
setup (void)
{
  instance = gst_vulkan_instance_new ();
  fail_unless (gst_vulkan_instance_open (instance, NULL));

  device = gst_vulkan_device_new_with_index (instance, 0);
  fail_unless (gst_vulkan_device_open (device, NULL));
}

static void
teardown (void)
{
  gst_clear_object (&device);
  gst_object_unref (instance);
}

static GstCaps *
make_h264_caps (const gchar * profile)
{
  return gst_caps_new_simple ("video/x-h264",
      "profile", G_TYPE_STRING, profile,
      "chroma-format", G_TYPE_STRING, "4:2:0",
      "bit-depth-luma", G_TYPE_UINT, 8,
      "bit-depth-chroma", G_TYPE_UINT, 8,
      "interlace-mode", G_TYPE_STRING, "progressive", NULL);
}

static GstCaps *
make_h264_encoded_caps (void)
{
  return gst_caps_new_simple ("video/x-h264",
      "stream-format", G_TYPE_STRING, "byte-stream",
      "alignment", G_TYPE_STRING, "au", NULL);
}

static GstBufferPool *
make_configured_pool (GstCaps * caps, VkBufferUsageFlags usage)
{
  GstBufferPool *pool = gst_vulkan_buffer_pool_new (device);
  GstStructure *config = gst_buffer_pool_get_config (pool);

  gst_buffer_pool_config_set_params (config, caps, 4096, 0, 0);
  gst_vulkan_buffer_pool_config_set_allocation_params (config, usage,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  fail_unless (gst_buffer_pool_set_config (pool, config));

  return pool;
}

static void
assert_config_size (GstCaps * caps, VkBufferUsageFlags usage, guint expected)
{
  GstBufferPool *pool = make_configured_pool (caps, usage);
  GstStructure *config = gst_buffer_pool_get_config (pool);
  guint size = 0;

  fail_unless (gst_buffer_pool_config_get_params (config, NULL, &size, NULL,
          NULL));
  fail_unless_equals_int (size, expected);

  gst_structure_free (config);
  gst_object_unref (pool);
}

static void
assert_config_rejected (GstCaps * caps, VkBufferUsageFlags usage)
{
  GstBufferPool *pool = gst_vulkan_buffer_pool_new (device);
  GstStructure *config = gst_buffer_pool_get_config (pool);

  gst_buffer_pool_config_set_params (config, caps, 4096, 0, 0);
  gst_vulkan_buffer_pool_config_set_allocation_params (config, usage,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  fail_if (gst_buffer_pool_set_config (pool, config));

  gst_object_unref (pool);
}

GST_START_TEST (test_config_decode_caps)
{
  GstCaps *caps = make_h264_caps ("high");

  assert_config_size (caps, VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR,
      GST_VULKAN_CODEC_BUFFER_MIN_SIZE);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_encode_caps)
{
  GstCaps *caps = make_h264_caps ("main");

  assert_config_size (caps, VK_BUFFER_USAGE_VIDEO_ENCODE_DST_BIT_KHR,
      GST_VULKAN_CODEC_BUFFER_MIN_SIZE);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_video_usage_without_profile_caps)
{
  GstCaps *caps = make_h264_encoded_caps ();

  assert_config_rejected (caps, VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_profile_caps_encoded_usage)
{
  GstCaps *caps = make_h264_caps ("high");

  assert_config_size (caps,
      VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
      4096);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_unexpected_video_usage)
{
  GstCaps *caps = make_h264_caps ("high");

  assert_config_rejected (caps, VK_BUFFER_USAGE_VIDEO_DECODE_DST_BIT_KHR);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_profile_invalid_caps)
{
  GstCaps *caps = gst_caps_new_simple ("video/x-h264",
      "profile", G_TYPE_STRING, "high", NULL);

  assert_config_rejected (caps, VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR);

  gst_caps_unref (caps);
}

GST_END_TEST;

GST_START_TEST (test_config_reconfigure)
{
  GstCaps *decode_caps = make_h264_caps ("high");
  GstCaps *encode_caps = make_h264_caps ("main");
  GstBufferPool *pool = make_configured_pool (decode_caps,
      VK_BUFFER_USAGE_VIDEO_DECODE_SRC_BIT_KHR);
  GstStructure *config = gst_buffer_pool_get_config (pool);

  gst_buffer_pool_config_set_params (config, encode_caps, 4096, 0, 0);
  gst_vulkan_buffer_pool_config_set_allocation_params (config,
      VK_BUFFER_USAGE_VIDEO_ENCODE_DST_BIT_KHR,
      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
  fail_unless (gst_buffer_pool_set_config (pool, config));

  gst_object_unref (pool);
  gst_caps_unref (decode_caps);
  gst_caps_unref (encode_caps);
}

GST_END_TEST;

static Suite *
vkbufferpool_suite (void)
{
  Suite *s = suite_create ("vkbufferpool");
  TCase *tc_basic = tcase_create ("general");
  gboolean have_instance;

  suite_add_tcase (s, tc_basic);
  tcase_add_checked_fixture (tc_basic, setup, teardown);

  instance = gst_vulkan_instance_new ();
  have_instance = gst_vulkan_instance_open (instance, NULL);
  gst_object_unref (instance);
  if (have_instance) {
    tcase_add_test (tc_basic, test_config_decode_caps);
    tcase_add_test (tc_basic, test_config_encode_caps);
    tcase_add_test (tc_basic, test_config_video_usage_without_profile_caps);
    tcase_add_test (tc_basic, test_config_profile_caps_encoded_usage);
    tcase_add_test (tc_basic, test_config_unexpected_video_usage);
    tcase_add_test (tc_basic, test_config_profile_invalid_caps);
    tcase_add_test (tc_basic, test_config_reconfigure);
  }

  return s;
}

#ifdef __APPLE__
GST_CHECK_MAIN_NOFORK (vkbufferpool);
#else
GST_CHECK_MAIN (vkbufferpool);
#endif

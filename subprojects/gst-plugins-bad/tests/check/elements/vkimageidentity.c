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
 * Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 * Boston, MA 02111-1307, USA.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <string.h>

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <gst/check/gstharness.h>
#include <gst/vulkan/vulkan.h>

#define WIDTH 4
#define HEIGHT 4
#define N_BUFFERS 3

static GstBuffer *
create_buffer (const GstVideoInfo * info, guint8 seed)
{
  GstBuffer *buf;
  GstMapInfo map_info;
  gsize i;

  buf = gst_buffer_new_allocate (NULL, GST_VIDEO_INFO_SIZE (info), NULL);
  fail_unless (buf != NULL);
  fail_unless (gst_buffer_map (buf, &map_info, GST_MAP_WRITE));
  for (i = 0; i < map_info.size; i++)
    map_info.data[i] = (i * 7 + seed) & 0xff;
  gst_buffer_unmap (buf, &map_info);

  return buf;
}

static void
check_buffer (const GstVideoInfo * info, GstBuffer * buf, guint8 seed)
{
  GstVideoFrame frame;
  guint x, y;

  fail_unless (gst_video_frame_map (&frame, info, buf, GST_MAP_READ));
  for (y = 0; y < HEIGHT; y++) {
    const guint8 *row = (const guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0)
        + y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);

    for (x = 0; x < WIDTH * 4; x++) {
      gsize i = y * GST_VIDEO_INFO_PLANE_STRIDE (info, 0) + x;

      fail_unless_equals_int (row[x], (i * 7 + seed) & 0xff);
    }
  }
  gst_video_frame_unmap (&frame);
}

GST_START_TEST (test_vulkan_image_identity)
{
  GstHarness *h =
      gst_harness_new_parse
      ("vulkanupload ! vulkanimageidentity ! vulkandownload");
  GstElement *identity;
  GstVulkanDevice *device;
  GstVideoInfo info;
  GstCaps *caps;
  guint i;

  fail_unless (gst_video_info_set_format (&info, GST_VIDEO_FORMAT_BGRA, WIDTH,
          HEIGHT));
  caps = gst_video_info_to_caps (&info);
  gst_harness_set_caps (h, gst_caps_ref (caps), caps);

  for (i = 0; i < N_BUFFERS; i++) {
    GstBuffer *outbuf;

    outbuf = gst_harness_push_and_pull (h, create_buffer (&info, i));
    fail_unless (outbuf != NULL);
    check_buffer (&info, outbuf, i);
    gst_buffer_unref (outbuf);
  }

  identity = gst_harness_find_element (h, "vulkanimageidentity");
  fail_unless (identity != NULL);
  device =
      gst_vulkan_video_filter_get_device (GST_VULKAN_VIDEO_FILTER (identity));
  fail_unless (GST_IS_VULKAN_DEVICE (device));
  g_object_add_weak_pointer (G_OBJECT (device), (gpointer *) & device);
  gst_object_unref (device);
  gst_object_unref (identity);

  gst_harness_teardown (h);

  /* anything the elements left behind keeps the device alive */
  fail_unless (device == NULL);
}

GST_END_TEST;

static Suite *
vkimageidentity_suite (void)
{
  Suite *s = suite_create ("vkimageidentity");
  TCase *tc_basic = tcase_create ("general");
  GstVulkanInstance *instance;
  gboolean have_instance;

  suite_add_tcase (s, tc_basic);

  instance = gst_vulkan_instance_new ();
  have_instance = gst_vulkan_instance_open (instance, NULL);
  gst_object_unref (instance);
  if (have_instance) {
    tcase_add_test (tc_basic, test_vulkan_image_identity);
  }

  return s;
}

#ifdef __APPLE__
GST_CHECK_MAIN_NOFORK (vkimageidentity);
#else
GST_CHECK_MAIN (vkimageidentity);
#endif

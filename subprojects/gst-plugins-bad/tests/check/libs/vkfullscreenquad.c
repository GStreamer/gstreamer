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

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <gst/vulkan/vulkan.h>

#include "identity.vert.h"
#include "identity.frag.h"
#include "solid_color.frag.h"

#define WIDTH 16
#define HEIGHT 16
#define N_DRAWS 3

static GstVulkanInstance *instance;
static GstVulkanDevice *device;
static GstVulkanQueue *queue;

static void
setup (void)
{
  instance = gst_vulkan_instance_new ();
  fail_unless (gst_vulkan_instance_open (instance, NULL));
  device = gst_vulkan_device_new_with_index (instance, 0);
  fail_unless (gst_vulkan_device_open (device, NULL));
  queue = gst_vulkan_device_select_queue (device, VK_QUEUE_GRAPHICS_BIT);
  fail_unless (GST_IS_VULKAN_QUEUE (queue));
}

static void
teardown (void)
{
  gst_object_unref (queue);
  gst_object_unref (device);
  gst_object_unref (instance);
}

static GstBuffer *
new_image_buffer (VkImageUsageFlags usage)
{
  GstBuffer *buffer = gst_buffer_new ();
  GstMemory *mem;

  mem = gst_vulkan_image_memory_alloc (device, VK_FORMAT_R8G8B8A8_UNORM, WIDTH,
      HEIGHT, VK_IMAGE_TILING_OPTIMAL, usage,
      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  fail_unless (gst_is_vulkan_image_memory (mem));
  gst_buffer_append_memory (buffer, mem);

  return buffer;
}

static GstVulkanFullScreenQuad *
new_quad (const gchar * frag_code, gsize frag_size)
{
  GstVulkanFullScreenQuad *quad;
  GstVulkanHandle *vert, *frag;
  GstVideoInfo info;
  GError *error = NULL;

  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, WIDTH, HEIGHT);

  quad = gst_vulkan_full_screen_quad_new (queue);
  fail_unless (gst_vulkan_full_screen_quad_set_info (quad, &info, &info));

  vert = gst_vulkan_create_shader (device, identity_vert, identity_vert_size,
      &error);
  fail_unless (vert != NULL, "%s", error ? error->message : "");
  frag = gst_vulkan_create_shader (device, frag_code, frag_size, &error);
  fail_unless (frag != NULL, "%s", error ? error->message : "");
  fail_unless (gst_vulkan_full_screen_quad_set_shaders (quad, vert, frag));
  gst_vulkan_handle_unref (vert);
  gst_vulkan_handle_unref (frag);

  return quad;
}

GST_START_TEST (test_draw_releases_command_buffer)
{
  gint queue_refcount = GST_OBJECT_REFCOUNT_VALUE (queue);
  GstVulkanFullScreenQuad *quad;
  GstBuffer *inbuf, *outbuf;
  GError *error = NULL;
  guint i;

  quad = new_quad (identity_frag, identity_frag_size);

  inbuf = new_image_buffer (VK_IMAGE_USAGE_SAMPLED_BIT);
  outbuf = new_image_buffer (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
  fail_unless (gst_vulkan_full_screen_quad_set_input_buffer (quad, inbuf,
          &error));
  fail_unless (gst_vulkan_full_screen_quad_set_output_buffer (quad, outbuf,
          &error));

  for (i = 0; i < N_DRAWS; i++) {
    fail_unless (gst_vulkan_full_screen_quad_draw (quad, &error), "%s",
        error ? error->message : "");
    fail_unless (gst_vulkan_operation_wait
        (gst_vulkan_full_screen_quad_get_operation (quad)));
  }

  gst_buffer_unref (inbuf);
  gst_buffer_unref (outbuf);
  gst_object_unref (quad);

  /* a command buffer left alive keeps its command pool, which keeps the
   * queue */
  fail_unless_equals_int (GST_OBJECT_REFCOUNT_VALUE (queue), queue_refcount);
}

GST_END_TEST;

GST_START_TEST (test_draw_without_input)
{
  GstVulkanFullScreenQuad *quad;
  GstBuffer *outbuf;
  GError *error = NULL;

  quad = new_quad (solid_color_frag, solid_color_frag_size);
  outbuf = new_image_buffer (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
  fail_unless (gst_vulkan_full_screen_quad_set_output_buffer (quad, outbuf,
          &error));

  fail_unless (gst_vulkan_full_screen_quad_draw (quad, &error), "%s",
      error ? error->message : "");
  fail_unless (gst_vulkan_operation_wait
      (gst_vulkan_full_screen_quad_get_operation (quad)));

  gst_buffer_unref (outbuf);
  gst_object_unref (quad);
}

GST_END_TEST;

static Suite *
vkfullscreenquad_suite (void)
{
  Suite *s = suite_create ("vkfullscreenquad");
  TCase *tc_basic = tcase_create ("general");
  gboolean have_instance;

  suite_add_tcase (s, tc_basic);
  tcase_add_checked_fixture (tc_basic, setup, teardown);

  instance = gst_vulkan_instance_new ();
  have_instance = gst_vulkan_instance_open (instance, NULL);
  gst_object_unref (instance);
  if (have_instance) {
    tcase_add_test (tc_basic, test_draw_releases_command_buffer);
    tcase_add_test (tc_basic, test_draw_without_input);
  }

  return s;
}

#ifdef __APPLE__
GST_CHECK_MAIN_NOFORK (vkfullscreenquad);
#else
GST_CHECK_MAIN (vkfullscreenquad);
#endif

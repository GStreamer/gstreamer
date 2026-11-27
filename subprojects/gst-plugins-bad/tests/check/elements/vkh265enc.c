/* GStreamer
 *
 * unit test for vkh265enc element
 * Copyright (C) 2026 Igalia, S.L.
 *     Author: Víctor Jáquez <vjaquez@igalia.com>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the Free Software Foundation, or (at your option) any later version.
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

#include <gst/check/check.h>
#include <gst/check/gstharness.h>

#include "vkbase.c"

GST_START_TEST (test_encode_single_frame)
{
  GstHarness *h;

  h = gst_harness_new_parse ("videotestsrc num-buffers=1 pattern=blue "
      "! vulkanupload ! vulkanh265enc ! h265parse");
  fail_unless (h, "No harness object");

  gst_harness_set_sink_caps_str (h,
      "video/x-h265, profile=main, width=(int)320, height=(int)240, "
      "framerate=(fraction)30/1");

  gst_harness_play (h);

  {
    GstBuffer *outbuf = gst_harness_pull (h);
    fail_unless (outbuf, "No buffer returned");

    {
      GstMapInfo map;
      gboolean ret = gst_buffer_map (outbuf, &map, GST_MAP_READ);
      fail_unless (ret, "Cannot map output buffer");
      GST_MEMDUMP ("encoded buffer", map.data, map.size);
      gst_buffer_unmap (outbuf, &map);
    }

    gst_buffer_unref (outbuf);
  }

  gst_harness_teardown (h);
}

GST_END_TEST;

/* Regression test: b-pyramid reordering used to stall the encoder when two
 * B frames of the same pyramid level were queued in the reorder list. */
GST_START_TEST (test_encode_b_pyramid)
{
  GstHarness *h;
  GstBuffer *buf;
  const guint num_frames = 10;
  guint n = 0;

  h = gst_harness_new_parse ("videotestsrc num-buffers=10 pattern=blue "
      "! vulkanupload ! vulkanh265enc b-frames=3 b-pyramid=true ! h265parse");
  fail_unless (h, "No harness object");

  gst_harness_set_sink_caps_str (h,
      "video/x-h265, profile=main, width=(int)320, height=(int)240, "
      "framerate=(fraction)30/1");

  gst_harness_play (h);

  while (gst_harness_pull_until_eos (h, &buf) && buf) {
    gst_buffer_unref (buf);
    n++;
  }

  fail_unless (n == num_frames, "Expected %u encoded frames, got %u",
      num_frames, n);

  gst_harness_teardown (h);
}

GST_END_TEST;

GST_START_TEST (test_queue_context_query_is_answered)
{
  vulkan_check_queue_context_query_answered ("vulkanh265enc",
      VK_QUEUE_VIDEO_ENCODE_BIT_KHR);
}

GST_END_TEST;

GST_START_TEST (test_unknown_context_query_is_forwarded)
{
  vulkan_check_context_query_forwarded ("vulkanh265enc",
      VULKAN_TEST_UNKNOWN_CONTEXT_TYPE);
}

GST_END_TEST;

static Suite *
vkh265enc_suite (void)
{
  Suite *s = suite_create ("vkh265enc");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);

  if (!vulkan_check_enc_available ("vulkanh265enc", NULL)) {
    GST_DEBUG ("Vulkan H.265 encoder not available, skipping tests");
    return s;
  }

  tcase_add_test (tc_chain, test_encode_single_frame);
  tcase_add_test (tc_chain, test_encode_b_pyramid);
  tcase_add_test (tc_chain, test_queue_context_query_is_answered);
  tcase_add_test (tc_chain, test_unknown_context_query_is_forwarded);

  return s;
}

GST_CHECK_MAIN (vkh265enc);

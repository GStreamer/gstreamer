/* GStreamer
 *
 * unit test for vulkanh265dec element
 * Copyright (C) 2026 Igalia, S.L.
 *     Author: Stéphane Cerveau <scerveau@igalia.com>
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

#include "vkbase.c"

GST_START_TEST (test_queue_context_query_is_answered)
{
  vulkan_check_queue_context_query_answered ("vulkanh265dec",
      VK_QUEUE_VIDEO_DECODE_BIT_KHR);
}

GST_END_TEST;

GST_START_TEST (test_unknown_context_query_is_forwarded)
{
  vulkan_check_context_query_forwarded ("vulkanh265dec",
      VULKAN_TEST_UNKNOWN_CONTEXT_TYPE);
}

GST_END_TEST;

static Suite *
vkh265dec_suite (void)
{
  Suite *s = suite_create ("vkh265dec");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);

  if (vulkan_check_element_available ("vulkanh265dec")) {
    tcase_add_test (tc_chain, test_queue_context_query_is_answered);
    tcase_add_test (tc_chain, test_unknown_context_query_is_forwarded);
  }

  return s;
}

GST_CHECK_MAIN (vkh265dec);

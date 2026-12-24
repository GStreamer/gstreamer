/* GStreamer
 *
 * Copyright (C) 2019 Matthew Waters <matthew@centricular.com>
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

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#include <gst/gst.h>
#include <gst/check/gstcheck.h>
#include <gst/vulkan/vulkan.h>

#if GST_VULKAN_HAVE_WINDOW_XCB
#ifdef HAVE_VALGRIND
#include <valgrind/valgrind.h>
#endif
#include <xcb/xcb.h>

#include <gst/vulkan/xcb/gstvkdisplay_xcb.h>
#include <gst/vulkan/xcb/gstvkwindow_xcb.h>
#endif

static GstVulkanDisplay *display;
static GstVulkanInstance *instance;

static void
setup (void)
{
  instance = gst_vulkan_instance_new ();
  fail_unless (gst_vulkan_instance_open (instance, NULL));
  display = gst_vulkan_display_new (instance);
}

static void
teardown (void)
{
  gst_object_unref (display);
  gst_object_unref (instance);
}

GST_START_TEST (test_window_new)
{
  GstVulkanWindow *window;
  GstVulkanDisplay *win_display;

  window = gst_vulkan_window_new (display);
  g_object_get (window, "display", &win_display, NULL);
  fail_unless (win_display == display);
  gst_object_unref (win_display);
  gst_object_unref (window);
}

GST_END_TEST;

#if GST_VULKAN_HAVE_WINDOW_XCB

#define XCB_TEST_TIMEOUT (5 * G_TIME_SPAN_SECOND)

typedef struct
{
  GMutex lock;
  GCond cond;
  guint active_callbacks;
  guint resize_count;
  guint draw_count;
  guint last_width;
  guint last_height;
} XCBWindowState;

typedef struct
{
  GstVulkanWindow *window;
  xcb_connection_t *connection;
  XCBWindowState state;
  gulong resize_handler;
  gulong draw_handler;
  gulong close_handler;
} XCBTestWindow;

static void
xcb_window_state_init (XCBWindowState * state)
{
  g_mutex_init (&state->lock);
  g_cond_init (&state->cond);
}

static void
xcb_window_state_clear (XCBWindowState * state)
{
  g_cond_clear (&state->cond);
  g_mutex_clear (&state->lock);
}

static void
xcb_window_state_enter_callback (XCBWindowState * state)
{
  g_mutex_lock (&state->lock);
  state->active_callbacks++;
  g_mutex_unlock (&state->lock);
}

static void
xcb_window_state_leave_callback (XCBWindowState * state)
{
  g_mutex_lock (&state->lock);
  state->active_callbacks--;
  g_cond_broadcast (&state->cond);
  g_mutex_unlock (&state->lock);
}

static void
_on_resize (GstVulkanWindow * window, guint width, guint height,
    gpointer user_data)
{
  XCBWindowState *state = user_data;

  xcb_window_state_enter_callback (state);
  g_mutex_lock (&state->lock);
  state->resize_count++;
  state->last_width = width;
  state->last_height = height;
  g_cond_broadcast (&state->cond);
  g_mutex_unlock (&state->lock);
  xcb_window_state_leave_callback (state);
}

static void
_on_draw (GstVulkanWindow * window, gpointer user_data)
{
  XCBWindowState *state = user_data;

  xcb_window_state_enter_callback (state);
  g_mutex_lock (&state->lock);
  state->draw_count++;
  g_cond_broadcast (&state->cond);
  g_mutex_unlock (&state->lock);
  xcb_window_state_leave_callback (state);
}

static gboolean
_on_close (GstVulkanWindow * window, gpointer user_data)
{
  return TRUE;
}

static void
xcb_window_state_reset (XCBWindowState * state)
{
  g_mutex_lock (&state->lock);
  state->resize_count = 0;
  state->draw_count = 0;
  state->last_width = 0;
  state->last_height = 0;
  g_mutex_unlock (&state->lock);
}

static void
xcb_window_state_get_counters (XCBWindowState * state, guint * resize_count,
    guint * draw_count)
{
  g_mutex_lock (&state->lock);
  *resize_count = state->resize_count;
  *draw_count = state->draw_count;
  g_mutex_unlock (&state->lock);
}

/* Wait until at least @min_resizes and @min_draws callbacks have run.  A zero
 * @width or @height matches any size. */
static gboolean
xcb_window_state_wait (XCBWindowState * state, guint min_resizes,
    guint min_draws, guint width, guint height)
{
  gint64 deadline = g_get_monotonic_time () + XCB_TEST_TIMEOUT;
  gboolean result = FALSE;

  g_mutex_lock (&state->lock);
  while (!(result = state->resize_count >= min_resizes
          && state->draw_count >= min_draws
          && (width == 0 || state->last_width == width)
          && (height == 0 || state->last_height == height))) {
    if (!g_cond_wait_until (&state->cond, &state->lock, deadline))
      break;
  }
  g_mutex_unlock (&state->lock);

  return result;
}

static GstVulkanDisplay *xcb_display;
static gchar *saved_window_choice;

/* Force the XCB backend so the tests do not depend on GST_VULKAN_WINDOW. */
static void
xcb_setup (void)
{
  GstVulkanInstance *vulkan_instance;
  const gchar *choice = g_getenv ("GST_VULKAN_WINDOW");

  saved_window_choice = g_strdup (choice);
  g_setenv ("GST_VULKAN_WINDOW", "xcb", TRUE);

  /* Use the public constructor so that the vulkandisplay debug category is
   * initialized before the XCB backend logs. */
  vulkan_instance = gst_vulkan_instance_new ();
  xcb_display = gst_vulkan_display_new_with_type (vulkan_instance,
      GST_VULKAN_DISPLAY_TYPE_XCB);
  gst_object_unref (vulkan_instance);

  if (!xcb_display)
    g_print ("No XCB display available, skipping XCB window tests\n");
}

static void
xcb_teardown (void)
{
  g_clear_pointer (&xcb_display, gst_object_unref);

  if (saved_window_choice) {
    g_setenv ("GST_VULKAN_WINDOW", saved_window_choice, TRUE);
    g_clear_pointer (&saved_window_choice, g_free);
  } else {
    g_unsetenv ("GST_VULKAN_WINDOW");
  }
}

static void
xcb_test_window_create (XCBTestWindow * tw)
{
  GType window_type;

  memset (tw, 0, sizeof (*tw));
  xcb_window_state_init (&tw->state);

  tw->connection = GST_VULKAN_DISPLAY_XCB_CONNECTION (xcb_display);

  tw->window = gst_vulkan_display_create_window (xcb_display);
  fail_unless (tw->window != NULL, "Failed to create an XCB window");

  /* GST_VULKAN_WINDOW_XCB() would reference a private symbol, so look the
   * type up by name instead. */
  window_type = g_type_from_name ("GstVulkanWindowXCB");
  fail_unless (window_type != 0, "GstVulkanWindowXCB is not registered");
  fail_unless (g_type_is_a (G_TYPE_FROM_INSTANCE (tw->window), window_type),
      "Created window is not a GstVulkanWindowXCB");

  tw->resize_handler = g_signal_connect (tw->window, "resize",
      G_CALLBACK (_on_resize), &tw->state);
  tw->draw_handler = g_signal_connect (tw->window, "draw",
      G_CALLBACK (_on_draw), &tw->state);
  tw->close_handler = g_signal_connect (tw->window, "close",
      G_CALLBACK (_on_close), NULL);
}

static void
xcb_test_window_destroy (XCBTestWindow * tw)
{
  gint64 deadline;
  gboolean drained = TRUE;

  g_signal_handler_disconnect (tw->window, tw->resize_handler);
  g_signal_handler_disconnect (tw->window, tw->draw_handler);

  gst_vulkan_window_close (tw->window);

  g_signal_handler_disconnect (tw->window, tw->close_handler);

  gst_object_unref (tw->window);

  deadline = g_get_monotonic_time () + XCB_TEST_TIMEOUT;
  g_mutex_lock (&tw->state.lock);
  while (tw->state.active_callbacks > 0) {
    if (!g_cond_wait_until (&tw->state.cond, &tw->state.lock, deadline)) {
      drained = FALSE;
      break;
    }
  }
  g_mutex_unlock (&tw->state.lock);

  xcb_window_state_clear (&tw->state);

  fail_unless (drained, "Timed out waiting for window callbacks to drain");
}

static void
xcb_test_window_open (XCBTestWindow * tw)
{
  GError *error = NULL;

  fail_unless (gst_vulkan_window_open (tw->window, &error),
      "Failed to open window: %s", error ? error->message : "unknown error");
  g_clear_error (&error);
}

#define XCB_WIN_ID(window) (((GstVulkanWindowXCB *)window)->win_id)

static void
xcb_test_window_query_geometry (XCBTestWindow * tw, guint * width,
    guint * height)
{
  xcb_get_geometry_cookie_t cookie;
  xcb_get_geometry_reply_t *reply;

  cookie = xcb_get_geometry (tw->connection, XCB_WIN_ID (tw->window));
  reply = xcb_get_geometry_reply (tw->connection, cookie, NULL);
  fail_unless (reply != NULL, "xcb_get_geometry failed");

  *width = reply->width;
  *height = reply->height;
  free (reply);
}

/* Sends a ConfigureNotify without nesting an event redraw. */
static void
xcb_test_window_send_configure (XCBTestWindow * tw, gint x, gint y,
    gint width, gint height)
{
  xcb_configure_notify_event_t event = {
    .response_type = XCB_CONFIGURE_NOTIFY,
    .event = XCB_WIN_ID (tw->window),
    .window = XCB_WIN_ID (tw->window),
    .x = x,
    .y = y,
    .width = width,
    .height = height
  };

  xcb_send_event (tw->connection, FALSE, XCB_WIN_ID (tw->window),
      XCB_EVENT_MASK_STRUCTURE_NOTIFY, (const char *) &event);
  xcb_flush (tw->connection);
}

static void
xcb_test_window_configure (XCBTestWindow * tw, guint width, guint height)
{
  uint32_t values[2] = { width, height };

  /* Deliberately unchecked: xcb_request_check() can consume the resulting
   * ConfigureNotify before the display event thread sees it. */
  xcb_configure_window (tw->connection, XCB_WIN_ID (tw->window),
      XCB_CONFIG_WINDOW_WIDTH | XCB_CONFIG_WINDOW_HEIGHT, values);
  xcb_flush (tw->connection);
}

/* Processes all events queued before a marker event and resets the
 * counters. */
static void
xcb_test_window_settle (XCBTestWindow * tw)
{
  guint width, height;

  /* Drain the Expose generated by mapping; otherwise it can satisfy the draw
   * count check below before the marker's redraw has run. */
  fail_unless (xcb_window_state_wait (&tw->state, 0, 1, 0, 0),
      "Timed out waiting for the initial expose");

  gst_vulkan_window_get_surface_dimensions (tw->window, &width, &height);

  xcb_window_state_reset (&tw->state);

  xcb_test_window_send_configure (tw, 0, 0, width + 2, height + 2);

  fail_unless (xcb_window_state_wait (&tw->state, 1, 1, width + 2, height + 2),
      "Timed out waiting for initial window events");

  xcb_window_state_reset (&tw->state);
}

static void
xcb_check_initial_size (gboolean request_size, gint request_width,
    gint request_height, guint expected_width, guint expected_height)
{
  XCBTestWindow tw;
  guint native_width, native_height;
  guint width, height;

  xcb_test_window_create (&tw);

  if (request_size)
    gst_vulkan_window_resize (tw.window, request_width, request_height);

  xcb_test_window_open (&tw);

  xcb_test_window_query_geometry (&tw, &native_width, &native_height);
  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);

  fail_unless_equals_uint64 (native_width, expected_width);
  fail_unless_equals_uint64 (native_height, expected_height);
  fail_unless_equals_uint64 (width, expected_width);
  fail_unless_equals_uint64 (height, expected_height);

  xcb_test_window_destroy (&tw);
}

GST_START_TEST (test_xcb_window_initial_size)
{
  if (!xcb_display)
    return;

  xcb_check_initial_size (FALSE, 0, 0, 320, 240);
  xcb_check_initial_size (TRUE, 800, 600, 800, 600);
  xcb_check_initial_size (TRUE, 65536, 240, 320, 240);
  xcb_check_initial_size (TRUE, -1, 240, 320, 240);
  xcb_check_initial_size (TRUE, 0, 300, 320, 240);
}

GST_END_TEST;

GST_START_TEST (test_xcb_window_resize_redraw)
{
  XCBTestWindow tw;
  guint native_width, native_height;
  guint width, height;

  if (!xcb_display)
    return;

  xcb_test_window_create (&tw);
  xcb_test_window_open (&tw);
  xcb_test_window_settle (&tw);

  xcb_test_window_send_configure (&tw, 0, 0, 640, 480);
  fail_unless (xcb_window_state_wait (&tw.state, 1, 1, 640, 480),
      "Timed out waiting for synthetic resize");

  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);
  fail_unless_equals_uint64 (width, 640);
  fail_unless_equals_uint64 (height, 480);

  xcb_window_state_reset (&tw.state);

  xcb_test_window_configure (&tw, 700, 500);
  fail_unless (xcb_window_state_wait (&tw.state, 1, 1, 700, 500),
      "Timed out waiting for native resize");

  xcb_test_window_query_geometry (&tw, &native_width, &native_height);
  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);
  fail_unless_equals_uint64 (native_width, 700);
  fail_unless_equals_uint64 (native_height, 500);
  fail_unless_equals_uint64 (width, 700);
  fail_unless_equals_uint64 (height, 500);

  xcb_test_window_destroy (&tw);
}

GST_END_TEST;

GST_START_TEST (test_xcb_window_resize_dedup)
{
  XCBTestWindow tw;
  guint width, height;
  guint resize_count, draw_count;

  if (!xcb_display)
    return;

  xcb_test_window_create (&tw);
  xcb_test_window_open (&tw);
  xcb_test_window_settle (&tw);

  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);

  /* Duplicate and move-only events must not emit anything; the differently
   * sized marker proves they were processed. */
  xcb_test_window_send_configure (&tw, 0, 0, width, height);
  xcb_test_window_send_configure (&tw, 10, 20, width, height);
  xcb_test_window_send_configure (&tw, 0, 0, 500, 400);

  fail_unless (xcb_window_state_wait (&tw.state, 1, 1, 500, 400),
      "Timed out waiting for marker resize");

  xcb_window_state_get_counters (&tw.state, &resize_count, &draw_count);
  fail_unless_equals_uint64 (resize_count, 1);
  fail_unless_equals_uint64 (draw_count, 1);

  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);
  fail_unless_equals_uint64 (width, 500);
  fail_unless_equals_uint64 (height, 400);

  xcb_test_window_destroy (&tw);
}

GST_END_TEST;

GST_START_TEST (test_xcb_window_resize_base_state)
{
  XCBTestWindow tw;
  guint native_width, native_height;
  guint width, height;
  guint resize_count, draw_count;

  if (!xcb_display)
    return;

  xcb_test_window_create (&tw);
  xcb_test_window_open (&tw);
  xcb_test_window_settle (&tw);

  xcb_test_window_query_geometry (&tw, &native_width, &native_height);

  gst_vulkan_window_resize (tw.window, 900, 700);
  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);
  fail_unless_equals_uint64 (width, 900);
  fail_unless_equals_uint64 (height, 700);

  xcb_window_state_reset (&tw.state);

  /* The event size differs from the direct resize and must repair the base
   * dimensions instead of being deduplicated. */
  xcb_test_window_send_configure (&tw, 0, 0, native_width, native_height);

  fail_unless (xcb_window_state_wait (&tw.state, 1, 1, native_width,
          native_height), "Timed out waiting for native-size configure event");

  xcb_window_state_get_counters (&tw.state, &resize_count, &draw_count);
  fail_unless_equals_uint64 (resize_count, 1);
  fail_unless_equals_uint64 (draw_count, 1);

  gst_vulkan_window_get_surface_dimensions (tw.window, &width, &height);
  fail_unless_equals_uint64 (width, native_width);
  fail_unless_equals_uint64 (height, native_height);

  xcb_test_window_destroy (&tw);
}

GST_END_TEST;

#endif /* GST_VULKAN_HAVE_WINDOW_XCB */

static Suite *
vkwindow_suite (void)
{
  Suite *s = suite_create ("vkwindow");
  TCase *tc_basic = tcase_create ("general");
#if GST_VULKAN_HAVE_WINDOW_XCB
  TCase *tc_xcb = tcase_create ("xcb");
#endif
  gboolean have_instance;

  suite_add_tcase (s, tc_basic);
  tcase_add_checked_fixture (tc_basic, setup, teardown);
#if GST_VULKAN_HAVE_WINDOW_XCB
  suite_add_tcase (s, tc_xcb);
  tcase_add_checked_fixture (tc_xcb, xcb_setup, xcb_teardown);
#endif

  instance = gst_vulkan_instance_new ();
  have_instance = gst_vulkan_instance_open (instance, NULL);
  gst_object_unref (instance);
  if (have_instance) {
    tcase_add_test (tc_basic, test_window_new);
#if GST_VULKAN_HAVE_WINDOW_XCB
#ifdef HAVE_VALGRIND
    /* FIXME: Re-enable once the XKB leaks and uninitialised event bytes
     * reported by Valgrind are fixed. */
    if (RUNNING_ON_VALGRIND)
      return s;
#endif
    tcase_add_test (tc_xcb, test_xcb_window_initial_size);
    tcase_add_test (tc_xcb, test_xcb_window_resize_redraw);
    tcase_add_test (tc_xcb, test_xcb_window_resize_dedup);
    tcase_add_test (tc_xcb, test_xcb_window_resize_base_state);
#endif
  }

  return s;
}

#ifdef __APPLE__
#if TARGET_OS_OSX
static int
run_tests ()
{
  Suite *s = vkwindow_suite ();
  return gst_check_run_suite_nofork (s, "vkwindow", __FILE__);
}

int
main (int argc, char **argv)
{
  /* gst_macos_main() is needed to setup an NSApplication,
   * otherwise this test will print a critical warning and fail on macOS */
  gst_check_init (&argc, &argv);
  return gst_macos_main_simple ((GstMainFuncSimple) run_tests, NULL);
}
#else
GST_CHECK_MAIN_NOFORK (vkwindow);
#endif
#else
GST_CHECK_MAIN (vkwindow);
#endif

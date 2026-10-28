/* GStreamer
* Copyright (C) 2026 Collabora Ltd.
*   @author: Jakub Adam <jakub.adam@collabora.com>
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

#include <glib/gstdio.h>
#include <gst/check/gstcheck.h>

/* Adding queue before oggdemux forces push mode. */
#define PUSH_MODE_DURATION_PIPELINE "filesrc name=src ! queue ! oggdemux ! fakesink"
#define PUSH_MODE_DURATION_PIPELINE_QUEUE2 "filesrc name=src ! queue2 ring-buffer-max-size=10000000 ! queue ! oggdemux ! fakesink"

gchar *path = NULL;

static void
setup_file (void)
{
  path = g_build_filename (GST_TEST_FILES_PATH, "opus-5s.ogg", NULL);
}

static void
cleanup_file (void)
{
  g_clear_pointer (&path, g_free);
}

static void
setup_file_truncated (void)
{
  gchar *orig_path =
      g_build_filename (GST_TEST_FILES_PATH, "opus-5s.ogg", NULL);
  gchar *contents = NULL;
  gsize length = 0;
  gboolean ret;
  gint fd;

  ret = g_file_get_contents (orig_path, &contents, &length, NULL);
  g_clear_pointer (&orig_path, g_free);
  fail_unless (ret);

  fd = g_file_open_tmp ("opus-5s-truncated.ogg-XXXXXX", &path, NULL);
  fail_if (fd == -1);
  fail_unless (g_close (fd, NULL));

  ret = g_file_set_contents (path, contents, length - 100, NULL);
  g_clear_pointer (&contents, g_free);
  if (!ret) {
    g_unlink (path);
    fail ();
  }
}

static void
cleanup_file_truncated (void)
{
  g_unlink (path);
  g_clear_pointer (&path, g_free);
}

static void
push_mode_duration_test (const gchar * pipeline_desc,
    gboolean should_find_duration)
{
  GstElement *pipeline, *src;
  GstStateChangeReturn ret;
  GstMessage *msg;
  gint64 duration;

  pipeline = gst_parse_launch (pipeline_desc, NULL);
  fail_unless (pipeline);

  src = gst_bin_get_by_name (GST_BIN (pipeline), "src");
  fail_unless (src);

  g_object_set (src, "location", path, NULL);
  gst_clear_object (&src);

  ret = gst_element_set_state (pipeline, GST_STATE_PLAYING);
  fail_unless_equals_int (ret, GST_STATE_CHANGE_ASYNC);

  /* Wait for duration change or error */
  msg = gst_bus_timed_pop_filtered (GST_ELEMENT_BUS (pipeline),
      GST_CLOCK_TIME_NONE,
      GST_MESSAGE_ERROR | GST_MESSAGE_DURATION_CHANGED | GST_MESSAGE_EOS);
  fail_unless (msg);
  if (should_find_duration) {
    fail_unless (GST_MESSAGE_TYPE (msg) == GST_MESSAGE_DURATION_CHANGED);
    gst_element_query_duration (pipeline, GST_FORMAT_TIME, &duration);
    fail_unless_equals_int64 (duration, 5 * GST_SECOND);
  } else {
    fail_unless (GST_MESSAGE_TYPE (msg) == GST_MESSAGE_EOS);
  }

  gst_clear_message (&msg);

  gst_element_set_state (pipeline, GST_STATE_NULL);
  gst_clear_object (&pipeline);
}

GST_START_TEST (test_push_mode_duration)
{
  push_mode_duration_test (PUSH_MODE_DURATION_PIPELINE, TRUE);
}

GST_END_TEST;

GST_START_TEST (test_push_mode_duration_queue2)
{
  push_mode_duration_test (PUSH_MODE_DURATION_PIPELINE_QUEUE2, TRUE);
}

GST_END_TEST;

GST_START_TEST (test_push_mode_duration_truncated_file)
{
  push_mode_duration_test (PUSH_MODE_DURATION_PIPELINE, FALSE);
}

GST_END_TEST;

GST_START_TEST (test_push_mode_duration_truncated_file_queue2)
{
  push_mode_duration_test (PUSH_MODE_DURATION_PIPELINE_QUEUE2, FALSE);
}

GST_END_TEST;

typedef struct
{
  GMutex lock;
  GCond cond;
  gboolean pad_added;
  gboolean release;
  GstElement *pipeline;
  GstStateChangeReturn stop_ret;
} StopDuringSetupData;

static void
pad_added_cb (GstElement * demux, GstPad * pad, StopDuringSetupData * data)
{
  g_mutex_lock (&data->lock);
  data->pad_added = TRUE;
  g_cond_broadcast (&data->cond);
  while (!data->release)
    g_cond_wait (&data->cond, &data->lock);
  g_mutex_unlock (&data->lock);
}

static gpointer
stop_pipeline (gpointer user_data)
{
  StopDuringSetupData *data = user_data;

  data->stop_ret = gst_element_set_state (data->pipeline, GST_STATE_NULL);
  return NULL;
}

GST_START_TEST (test_stop_during_initial_seek)
{
  GstElement *pipeline = gst_pipeline_new (NULL);
  GstElement *source = gst_element_factory_make ("filesrc", NULL);
  GstElement *demux = gst_element_factory_make ("oggdemux", NULL);
  gchar *path =
      g_build_filename (GST_TEST_FILES_PATH, "theora-vorbis.ogg", NULL);
  StopDuringSetupData data = {.pipeline = pipeline };
  GstPad *sinkpad;
  GstTask *task;
  GThread *thread;
  GstTaskState final_task_state;

  fail_unless (pipeline && source && demux);
  g_mutex_init (&data.lock);
  g_cond_init (&data.cond);
  g_object_set (source, "location", path, NULL);
  g_free (path);
  gst_bin_add_many (GST_BIN (pipeline), source, demux, NULL);
  fail_unless (gst_element_link (source, demux));
  sinkpad = gst_element_get_static_pad (demux, "sink");
  g_signal_connect (demux, "pad-added", G_CALLBACK (pad_added_cb), &data);
  fail_if (gst_element_set_state (pipeline,
          GST_STATE_PAUSED) == GST_STATE_CHANGE_FAILURE);

  /* Hold initial seek setup while shutdown detaches the original task. */
  g_mutex_lock (&data.lock);
  while (!data.pad_added)
    g_cond_wait (&data.cond, &data.lock);
  g_mutex_unlock (&data.lock);

  GST_OBJECT_LOCK (sinkpad);
  task = gst_object_ref (GST_PAD_TASK (sinkpad));
  GST_OBJECT_UNLOCK (sinkpad);

  thread = g_thread_new ("stop-ogg", stop_pipeline, &data);
  /* Initial seek setup has paused this task. Stopping it signals its
   * condition, after detaching it from the pad. */
  GST_OBJECT_LOCK (task);
  while (GST_TASK_STATE (task) != GST_TASK_STOPPED)
    GST_TASK_WAIT (task);
  GST_OBJECT_UNLOCK (task);

  g_mutex_lock (&data.lock);
  data.release = TRUE;
  g_cond_broadcast (&data.cond);
  g_mutex_unlock (&data.lock);
  g_thread_join (thread);
  gst_object_unref (task);
  final_task_state = gst_pad_get_task_state (sinkpad);

  /* Clean up a replacement task before asserting, so a failure cannot hang
   * gst_deinit while it waits for that task to stop. */
  gst_pad_stop_task (sinkpad);
  gst_object_unref (sinkpad);
  gst_object_unref (pipeline);
  g_mutex_clear (&data.lock);
  g_cond_clear (&data.cond);

  fail_if (data.stop_ret == GST_STATE_CHANGE_FAILURE);
  fail_unless_equals_int (final_task_state, GST_TASK_STOPPED);
}

GST_END_TEST;

static Suite *
oggdemux_suite (void)
{
  Suite *s = suite_create ("oggdemux");
  TCase *tc_chain;

  tc_chain = tcase_create ("general");
  suite_add_tcase (s, tc_chain);
  tcase_add_checked_fixture (tc_chain, setup_file, cleanup_file);
  tcase_add_test (tc_chain, test_push_mode_duration);
  tcase_add_test (tc_chain, test_push_mode_duration_queue2);

  /* Getting duration of truncated Ogg files will fail, but it should not hang
   * the pipeline. */
  tc_chain = tcase_create ("truncated");
  suite_add_tcase (s, tc_chain);
  tcase_add_checked_fixture (tc_chain, setup_file_truncated,
      cleanup_file_truncated);
  /* Check's timeout setter aborts without fork support on Windows.
   * Meson's process timeout covers that platform. */
#ifndef G_OS_WIN32
  /* Pipelines with queue2 can hang indefinitely on test failure, but duration
   * should be determined very quickly. Don't let meson test wait the whole 180s
   * before timing out. */
  tcase_set_timeout (tc_chain, 5);
#endif
  tcase_add_test (tc_chain, test_push_mode_duration_truncated_file);
  tcase_add_test (tc_chain, test_push_mode_duration_truncated_file_queue2);

  tc_chain = tcase_create ("shutdown");
  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_stop_during_initial_seek);

  return s;
}

GST_CHECK_MAIN (oggdemux);

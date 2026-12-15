/* GStreamer
 * Copyright (C) 2026 Edward Hervey <edward@centricular.com>
 *
 * Unit tests for URI scheme validation in the adaptive streaming demuxers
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
#include <gst/uridownloader/gsturidownloader.h>

#include "test_http_src.h"

#define TS_PACKET_LEN 188

/* A manifest referencing a local file, provided as a data URI so that the
 * manifest itself is not local. */
#define REMOTE_MANIFEST_DATA_URI \
  "data:application/vnd.apple.mpegurl;base64," \
  "I0VYVE0zVQojRVhULVgtVEFSR0VURFVSQVRJT046MQojRVhUSU5GOjEsVGVzdApmaWxlOi8vL2V0Yy9wYXNzd2QKI0VYVC1YLUVORExJU1QK"

static void
assert_scheme_rejected (GstMessage * msg)
{
  GError *error = NULL;
  gchar *dbg_info = NULL;

  gst_message_parse_error (msg, &error, &dbg_info);
  GST_DEBUG ("Error: %s", GST_STR_NULL (error ? error->message : NULL));
  g_clear_error (&error);
  fail_unless (dbg_info != NULL, "Missing debug info");
  fail_unless (g_strstr_len (dbg_info, -1, "URI scheme not allowed") != NULL,
      "Unexpected error: %s", dbg_info);
  g_free (dbg_info);
}

/* Runs a pipeline and checks that it terminates with @expected. Errors are
 * expected to be scheme rejections. */
static void
check_pipeline (const gchar * launch, GstMessageType expected)
{
  GstElement *pipeline;
  GstBus *bus;
  GstMessage *msg;

  pipeline = gst_parse_launch (launch, NULL);
  fail_unless (pipeline != NULL);
  bus = gst_element_get_bus (pipeline);
  fail_unless (gst_element_set_state (pipeline,
          GST_STATE_PLAYING) != GST_STATE_CHANGE_FAILURE);

  msg = gst_bus_timed_pop_filtered (bus, 10 * GST_SECOND,
      GST_MESSAGE_ERROR | GST_MESSAGE_EOS);
  fail_unless (msg != NULL, "Timed out waiting for EOS or error");
  fail_unless_equals_int (GST_MESSAGE_TYPE (msg), expected);
  if (expected == GST_MESSAGE_ERROR)
    assert_scheme_rejected (msg);

  gst_element_set_state (pipeline, GST_STATE_NULL);

  gst_message_unref (msg);
  gst_object_unref (bus);
  gst_object_unref (pipeline);
}

GST_START_TEST (test_hlsdemux_remote_manifest_file_uri)
{
  gchar *launch;

  launch = g_strdup_printf ("dataurisrc uri=\"%s\" ! hlsdemux ! fakesink",
      REMOTE_MANIFEST_DATA_URI);
  check_pipeline (launch, GST_MESSAGE_ERROR);
  g_free (launch);
}

GST_END_TEST;

static GByteArray *
generate_transport_stream (guint num_packets)
{
  GByteArray *ts = g_byte_array_sized_new (num_packets * TS_PACKET_LEN);
  guint i;

  for (i = 0; i < num_packets; i++) {
    guint8 packet[TS_PACKET_LEN];

    memset (packet, 0xFF, sizeof (packet));
    packet[0] = 0x47;
    packet[1] = 0x1F;
    packet[2] = 0xFF;
    packet[3] = i & 0x0F;
    g_byte_array_append (ts, packet, sizeof (packet));
  }

  return ts;
}

/* A local manifest may reference local files. */
GST_START_TEST (test_hlsdemux_local_manifest_file_uri)
{
  const gchar *manifest =
      "#EXTM3U\n"
      "#EXT-X-TARGETDURATION:1\n"
      "#EXTINF:1,Test\n" "segment.ts\n" "#EXT-X-ENDLIST\n";
  gchar *tmpdir;
  gchar *manifest_path;
  gchar *segment_path;
  gchar *launch;
  GByteArray *segment;
  GError *error = NULL;

  tmpdir = g_dir_make_tmp ("gst-adaptive-uri-XXXXXX", &error);
  fail_unless (tmpdir != NULL, "%s",
      GST_STR_NULL (error ? error->message : NULL));

  manifest_path = g_build_filename (tmpdir, "manifest.m3u8", NULL);
  segment_path = g_build_filename (tmpdir, "segment.ts", NULL);
  segment = generate_transport_stream (30);

  fail_unless (g_file_set_contents (manifest_path, manifest, -1, &error),
      "%s", GST_STR_NULL (error ? error->message : NULL));
  fail_unless (g_file_set_contents (segment_path,
          (const gchar *) segment->data, segment->len, &error),
      "%s", GST_STR_NULL (error ? error->message : NULL));

  launch = g_strdup_printf ("filesrc location=\"%s\" ! hlsdemux ! fakesink",
      manifest_path);
  check_pipeline (launch, GST_MESSAGE_EOS);

  g_remove (segment_path);
  g_remove (manifest_path);
  g_rmdir (tmpdir);

  g_byte_array_free (segment, TRUE);
  g_free (segment_path);
  g_free (manifest_path);
  g_free (launch);
  g_free (tmpdir);
  g_clear_error (&error);
}

GST_END_TEST;

GST_START_TEST (test_uri_downloader_scheme_policy)
{
  static const gchar *allowed[] = {
    "http://example.com/segment",
    "https://example.com/segment",
    "data:,x",
  };
  static const gchar *denied[] = {
    "file:///etc/passwd",
    "FILE:///etc/passwd",
    "file:/etc/passwd",
    "multifile:///etc/passwd",
    "not-a-uri",
  };
  GstUriDownloader *downloader;
  GstFragment *fragment;
  GError *error = NULL;
  guint i;

  downloader = gst_uri_downloader_new ();

  for (i = 0; i < G_N_ELEMENTS (allowed); i++)
    fail_unless (gst_uri_downloader_uri_is_allowed (downloader, allowed[i]),
        "%s should be allowed", allowed[i]);
  for (i = 0; i < G_N_ELEMENTS (denied); i++)
    fail_if (gst_uri_downloader_uri_is_allowed (downloader, denied[i]),
        "%s should be denied", denied[i]);

  /* The rejection must reach the caller of the download API */
  fragment = gst_uri_downloader_fetch_uri (downloader, "file:///etc/passwd",
      NULL, FALSE, FALSE, TRUE, &error);
  fail_unless (fragment == NULL);
  fail_unless (g_error_matches (error, GST_URI_ERROR,
          GST_URI_ERROR_UNSUPPORTED_PROTOCOL));

  /* A local manifest may reference local files */
  gst_uri_downloader_set_allow_file_uris (downloader, TRUE);
  fail_unless (gst_uri_downloader_uri_is_allowed (downloader,
          "file:///etc/passwd"));
  fail_if (gst_uri_downloader_uri_is_allowed (downloader,
          "multifile:///etc/passwd"));

  gst_uri_downloader_set_allow_file_uris (downloader, FALSE);
  fail_if (gst_uri_downloader_uri_is_allowed (downloader,
          "file:///etc/passwd"));

  g_clear_error (&error);
  gst_object_unref (downloader);
}

GST_END_TEST;

#define TEST_HTTP_BODY_SIZE 4

static gboolean
test_http_src_start (GstTestHTTPSrc * src, const gchar * uri,
    GstTestHTTPSrcInput * input_data, gpointer user_data)
{
  input_data->size = TEST_HTTP_BODY_SIZE;
  return TRUE;
}

static GstFlowReturn
test_http_src_create (GstTestHTTPSrc * src, guint64 offset, guint length,
    GstBuffer ** retbuf, gpointer context, gpointer user_data)
{
  *retbuf = gst_buffer_new_allocate (NULL, length, NULL);
  gst_buffer_memset (*retbuf, 0, 0, length);
  return GST_FLOW_OK;
}

GST_START_TEST (test_uri_downloader_get_after_head)
{
  static const GstTestHTTPSrcCallbacks callbacks = {
    test_http_src_start, test_http_src_create
  };
  GstUriDownloader *downloader;
  GstFragment *fragment;
  GstBuffer *buffer;

  fail_unless (gst_test_http_src_register_plugin (gst_registry_get (),
          "testhttpsrc"));
  gst_test_http_src_install_callbacks (&callbacks, NULL);

  downloader = gst_uri_downloader_new ();

  /* A fully negative range makes the downloader send a HEAD request */
  fragment = gst_uri_downloader_fetch_uri_with_range (downloader,
      "http://unit.test/head", NULL, FALSE, FALSE, TRUE, -1, -1, NULL);
  fail_unless (fragment != NULL);
  g_object_unref (fragment);

  /* The source element is reused for the next download */
  fragment = gst_uri_downloader_fetch_uri (downloader,
      "http://unit.test/get", NULL, FALSE, FALSE, TRUE, NULL);
  fail_unless (fragment != NULL);
  buffer = gst_fragment_get_buffer (fragment);
  fail_unless (buffer != NULL);
  fail_unless_equals_int (gst_buffer_get_size (buffer), TEST_HTTP_BODY_SIZE);
  gst_buffer_unref (buffer);
  g_object_unref (fragment);

  gst_object_unref (downloader);
}

GST_END_TEST;

static Suite *
adaptive_demux_uri_suite (void)
{
  Suite *s = suite_create ("adaptive_demux_uri");
  TCase *tc_demux = tcase_create ("hlsdemux");
  TCase *tc_downloader = tcase_create ("uridownloader");

  tcase_add_test (tc_demux, test_hlsdemux_remote_manifest_file_uri);
  tcase_add_test (tc_demux, test_hlsdemux_local_manifest_file_uri);
  tcase_add_test (tc_downloader, test_uri_downloader_scheme_policy);
  tcase_add_test (tc_downloader, test_uri_downloader_get_after_head);
  suite_add_tcase (s, tc_demux);
  suite_add_tcase (s, tc_downloader);

  return s;
}

GST_CHECK_MAIN (adaptive_demux_uri);

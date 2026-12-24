/* GStreamer ristsink unit tests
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

#include <string.h>
#include <gio/gio.h>
#include <gst/check/check.h>
#include <gst/rtp/rtp.h>

#define MEDIA_SSRC 0x12345678

static void
on_collision (GObject * rtpbin, guint session, guint ssrc, gint * count)
{
  g_atomic_int_inc (count);
}

static GstBuffer *
make_rtp (guint16 seqnum)
{
  GstRTPBuffer rtp = GST_RTP_BUFFER_INIT;
  const guint payload_size = 188;
  GstBuffer *buf = gst_rtp_buffer_new_allocate (payload_size, 0, 0);

  gst_rtp_buffer_map (buf, GST_MAP_WRITE, &rtp);
  gst_rtp_buffer_set_payload_type (&rtp, 33);
  gst_rtp_buffer_set_ssrc (&rtp, MEDIA_SSRC);
  gst_rtp_buffer_set_seq (&rtp, seqnum);
  gst_rtp_buffer_set_timestamp (&rtp, seqnum * 90);
  memset (gst_rtp_buffer_get_payload (&rtp), 0, payload_size);
  gst_rtp_buffer_unmap (&rtp);
  return buf;
}

/* Build a RIST TR-06-1 receiver compound packet: an empty RR (section
 * 5.2.3) or a full RR, followed by SDES, using @ssrc as SSRC of sender like
 * librist does (the media SSRC). */
static GstBuffer *
make_rist_rr (guint32 ssrc, gboolean empty)
{
  GstRTCPBuffer rtcp = GST_RTCP_BUFFER_INIT;
  GstRTCPPacket packet;
  GstBuffer *buf = gst_rtcp_buffer_new (1500);

  gst_rtcp_buffer_map (buf, GST_MAP_READWRITE, &rtcp);
  fail_unless (gst_rtcp_buffer_add_packet (&rtcp, GST_RTCP_TYPE_RR, &packet));
  gst_rtcp_packet_rr_set_ssrc (&packet, ssrc);
  if (!empty)
    gst_rtcp_packet_add_rb (&packet, ssrc, 0, 0, 0, 0, 0, 0);
  fail_unless (gst_rtcp_buffer_add_packet (&rtcp, GST_RTCP_TYPE_SDES, &packet));
  gst_rtcp_packet_sdes_add_item (&packet, ssrc);
  gst_rtcp_packet_sdes_add_entry (&packet, GST_RTCP_SDES_CNAME, 9,
      (const guint8 *) "127.0.0.1");
  gst_rtcp_buffer_unmap (&rtcp);
  return buf;
}

static void
run_rr_collision_test (gboolean empty)
{
  GstElement *pipeline, *src, *sink, *rtpbin;
  GSocket *rtp_sock, *rtcp_sock;
  GSocketAddress *addr, *from = NULL;
  GInetAddress *lo;
  guint16 port;
  gint collisions = 0;
  guint32 rtp_ssrc = 0;
  guint8 data[1500];
  gssize len;
  gint i;
  GstCaps *caps;

  lo = g_inet_address_new_loopback (G_SOCKET_FAMILY_IPV4);

  /* find a free even port pair */
  for (port = 25000;; port += 2) {
    rtp_sock = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
        G_SOCKET_PROTOCOL_UDP, NULL);
    rtcp_sock = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
        G_SOCKET_PROTOCOL_UDP, NULL);
    addr = g_inet_socket_address_new (lo, port);
    if (g_socket_bind (rtp_sock, addr, FALSE, NULL)) {
      g_object_unref (addr);
      addr = g_inet_socket_address_new (lo, port + 1);
      if (g_socket_bind (rtcp_sock, addr, FALSE, NULL)) {
        g_object_unref (addr);
        break;
      }
    }
    g_object_unref (addr);
    g_object_unref (rtp_sock);
    g_object_unref (rtcp_sock);
    fail_if (port > 26000);
  }
  g_socket_set_timeout (rtcp_sock, 2);

  pipeline = gst_pipeline_new (NULL);
  src = gst_element_factory_make ("appsrc", NULL);
  sink = gst_element_factory_make ("ristsink", NULL);
  fail_unless (src && sink);
  caps = gst_caps_from_string ("application/x-rtp, media=video, "
      "encoding-name=MP2T, clock-rate=90000, payload=33, ssrc=(uint)305419896");
  g_object_set (src, "caps", caps, "format", GST_FORMAT_TIME,
      "is-live", TRUE, "do-timestamp", TRUE, NULL);
  gst_caps_unref (caps);
  g_object_set (sink, "address", "127.0.0.1", "port", port,
      "min-rtcp-interval", 10, NULL);
  gst_bin_add_many (GST_BIN (pipeline), src, sink, NULL);
  fail_unless (gst_element_link (src, sink));

  rtpbin = gst_bin_get_by_name (GST_BIN (sink), "rist_send_rtpbin");
  fail_unless (rtpbin);
  g_signal_connect (rtpbin, "on-ssrc-collision", G_CALLBACK (on_collision),
      &collisions);

  fail_unless (gst_element_set_state (pipeline, GST_STATE_PLAYING) !=
      GST_STATE_CHANGE_FAILURE);
  {
    GstFlowReturn flow;
    GstBuffer *buf = make_rtp (1000);

    g_signal_emit_by_name (src, "push-buffer", buf, &flow);
    gst_buffer_unref (buf);
  }
  fail_unless_equals_int (gst_element_get_state (pipeline, NULL, NULL,
          5 * GST_SECOND), GST_STATE_CHANGE_SUCCESS);

  for (i = 0; i < 10; i++) {
    GstFlowReturn flow;
    GstBuffer *buf = make_rtp (i);

    g_signal_emit_by_name (src, "push-buffer", buf, &flow);
    gst_buffer_unref (buf);
    fail_unless_equals_int (flow, GST_FLOW_OK);

    /* Learn the media SSRC and the sender RTCP address from the SR */
    len = g_socket_receive_from (rtcp_sock, from ? NULL : &from,
        (gchar *) data, sizeof (data), NULL, NULL);
    /* after a collision our source is BYE and SR may stop */
    if (len <= 8 || g_atomic_int_get (&collisions) > 0)
      break;
    if (!rtp_ssrc)
      rtp_ssrc = GST_READ_UINT32_BE (data + 4);
    fail_unless_equals_int (rtp_ssrc, MEDIA_SSRC);

    {
      GstBuffer *rr = make_rist_rr (rtp_ssrc, empty);
      GstMapInfo map;

      gst_buffer_map (rr, &map, GST_MAP_READ);
      fail_unless (g_socket_send_to (rtcp_sock, from, (gchar *) map.data,
              map.size, NULL, NULL) == map.size);
      gst_buffer_unmap (rr, &map);
      gst_buffer_unref (rr);
    }
  }

  fail_unless_equals_int (g_atomic_int_get (&collisions), 0);

  gst_element_set_state (pipeline, GST_STATE_NULL);
  gst_object_unref (rtpbin);
  gst_object_unref (pipeline);
  g_object_unref (from);
  g_object_unref (rtp_sock);
  g_object_unref (rtcp_sock);
  g_object_unref (lo);
}

GST_START_TEST (test_empty_rr_with_media_ssrc)
{
  run_rr_collision_test (TRUE);
}

GST_END_TEST;

GST_START_TEST (test_rr_with_media_ssrc)
{
  run_rr_collision_test (FALSE);
}

GST_END_TEST;

static Suite *
ristsink_suite (void)
{
  Suite *s = suite_create ("ristsink");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_set_timeout (tc_chain, 30);
  tcase_add_test (tc_chain, test_empty_rr_with_media_ssrc);
  tcase_add_test (tc_chain, test_rr_with_media_ssrc);

  return s;
}

GST_CHECK_MAIN (ristsink);

/* GStreamer ristsrc unit tests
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
send_rtp (GSocket * sock, GSocketAddress * to, guint16 seqnum)
{
  GstRTPBuffer rtp = GST_RTP_BUFFER_INIT;
  const guint payload_size = 188;
  GstBuffer *buf = gst_rtp_buffer_new_allocate (payload_size, 0, 0);
  GstMapInfo map;

  gst_rtp_buffer_map (buf, GST_MAP_WRITE, &rtp);
  gst_rtp_buffer_set_payload_type (&rtp, 33);
  gst_rtp_buffer_set_ssrc (&rtp, MEDIA_SSRC);
  gst_rtp_buffer_set_seq (&rtp, seqnum);
  gst_rtp_buffer_set_timestamp (&rtp, seqnum * 3600);
  memset (gst_rtp_buffer_get_payload (&rtp), 0, payload_size);
  gst_rtp_buffer_unmap (&rtp);

  gst_buffer_map (buf, &map, GST_MAP_READ);
  fail_unless (g_socket_send_to (sock, to, (gchar *) map.data, map.size,
          NULL, NULL) == map.size);
  gst_buffer_unmap (buf, &map);
  gst_buffer_unref (buf);
}

/* RIST TR-06-1 sections 5.2.3 to 5.2.5, as implemented by librist: RR and
 * SDES sent by the receiver carry the media SSRC. */
GST_START_TEST (test_rtcp_uses_media_ssrc)
{
  GstElement *pipeline, *src, *sink;
  GSocket *rtp_sock, *rtcp_sock;
  GSocketAddress *rtp_to, *rtcp_to, *addr;
  GInetAddress *lo;
  guint16 port;
  guint8 data[1500];
  gint i, n_rr = 0, n_sdes = 0;

  lo = g_inet_address_new_loopback (G_SOCKET_FAMILY_IPV4);

  /* sender side sockets, RTCP is sent from here so ristsrc learns our address */
  rtp_sock = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
      G_SOCKET_PROTOCOL_UDP, NULL);
  rtcp_sock = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
      G_SOCKET_PROTOCOL_UDP, NULL);
  addr = g_inet_socket_address_new (lo, 0);
  fail_unless (g_socket_bind (rtp_sock, addr, FALSE, NULL));
  fail_unless (g_socket_bind (rtcp_sock, addr, FALSE, NULL));
  g_object_unref (addr);
  g_socket_set_timeout (rtcp_sock, 2);

  /* find a free even port pair for ristsrc */
  for (port = 27000;; port += 2) {
    GSocket *a = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
        G_SOCKET_PROTOCOL_UDP, NULL);
    GSocket *b = g_socket_new (G_SOCKET_FAMILY_IPV4, G_SOCKET_TYPE_DATAGRAM,
        G_SOCKET_PROTOCOL_UDP, NULL);
    GSocketAddress *aa = g_inet_socket_address_new (lo, port);
    GSocketAddress *ba = g_inet_socket_address_new (lo, port + 1);
    gboolean ok = g_socket_bind (a, aa, FALSE, NULL) &&
        g_socket_bind (b, ba, FALSE, NULL);

    g_object_unref (aa);
    g_object_unref (ba);
    g_object_unref (a);
    g_object_unref (b);
    if (ok)
      break;
    fail_if (port > 28000);
  }
  rtp_to = g_inet_socket_address_new (lo, port);
  rtcp_to = g_inet_socket_address_new (lo, port + 1);

  pipeline = gst_pipeline_new (NULL);
  src = gst_element_factory_make ("ristsrc", NULL);
  sink = gst_element_factory_make ("fakesink", NULL);
  fail_unless (src && sink);
  g_object_set (src, "address", "127.0.0.1", "port", port,
      "min-rtcp-interval", 10, NULL);
  g_object_set (sink, "async", FALSE, NULL);
  gst_bin_add_many (GST_BIN (pipeline), src, sink, NULL);
  fail_unless (gst_element_link (src, sink));
  fail_unless (gst_element_set_state (pipeline, GST_STATE_PLAYING) !=
      GST_STATE_CHANGE_FAILURE);

  /* Let ristsrc learn our RTCP address with a minimal SR */
  {
    GstBuffer *sr = gst_rtcp_buffer_new (1500);
    GstRTCPBuffer rtcp = GST_RTCP_BUFFER_INIT;
    GstRTCPPacket packet;
    GstMapInfo map;

    gst_rtcp_buffer_map (sr, GST_MAP_READWRITE, &rtcp);
    gst_rtcp_buffer_add_packet (&rtcp, GST_RTCP_TYPE_SR, &packet);
    gst_rtcp_packet_sr_set_sender_info (&packet, MEDIA_SSRC, 0, 0, 0, 0);
    gst_rtcp_buffer_add_packet (&rtcp, GST_RTCP_TYPE_SDES, &packet);
    gst_rtcp_packet_sdes_add_item (&packet, MEDIA_SSRC);
    gst_rtcp_packet_sdes_add_entry (&packet, GST_RTCP_SDES_CNAME, 4,
        (const guint8 *) "test");
    gst_rtcp_buffer_unmap (&rtcp);
    gst_buffer_map (sr, &map, GST_MAP_READ);
    g_socket_send_to (rtcp_sock, rtcp_to, (gchar *) map.data, map.size,
        NULL, NULL);
    gst_buffer_unmap (sr, &map);
    gst_buffer_unref (sr);
  }

  for (i = 0; i < 100 && n_rr < 3; i++) {
    GstRTCPBuffer rtcp = GST_RTCP_BUFFER_INIT;
    GstRTCPPacket packet;
    GstBuffer *buf;
    gssize len;
    gboolean more;

    send_rtp (rtp_sock, rtp_to, i);
    g_usleep (20 * 1000);

    if (!g_socket_condition_check (rtcp_sock, G_IO_IN))
      continue;

    len = g_socket_receive (rtcp_sock, (gchar *) data, sizeof (data), NULL,
        NULL);
    fail_unless (len > 0);

    buf = gst_buffer_new_memdup (data, len);
    fail_unless (gst_rtcp_buffer_map (buf, GST_MAP_READ, &rtcp));
    for (more = gst_rtcp_buffer_get_first_packet (&rtcp, &packet); more;
        more = gst_rtcp_packet_move_to_next (&packet)) {
      if (gst_rtcp_packet_get_type (&packet) == GST_RTCP_TYPE_RR) {
        fail_unless_equals_int (gst_rtcp_packet_rr_get_ssrc (&packet),
            MEDIA_SSRC);
        n_rr++;
      } else if (gst_rtcp_packet_get_type (&packet) == GST_RTCP_TYPE_SDES) {
        fail_unless (gst_rtcp_packet_sdes_first_item (&packet));
        fail_unless_equals_int (gst_rtcp_packet_sdes_get_ssrc (&packet),
            MEDIA_SSRC);
        n_sdes++;
      }
    }
    gst_rtcp_buffer_unmap (&rtcp);
    gst_buffer_unref (buf);
  }

  fail_unless (n_rr > 0);
  fail_unless (n_sdes > 0);

  gst_element_set_state (pipeline, GST_STATE_NULL);
  gst_object_unref (pipeline);
  g_object_unref (rtp_to);
  g_object_unref (rtcp_to);
  g_object_unref (rtp_sock);
  g_object_unref (rtcp_sock);
  g_object_unref (lo);
}

GST_END_TEST;

static Suite *
ristsrc_suite (void)
{
  Suite *s = suite_create ("ristsrc");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_set_timeout (tc_chain, 30);
  tcase_add_test (tc_chain, test_rtcp_uses_media_ssrc);

  return s;
}

GST_CHECK_MAIN (ristsrc);

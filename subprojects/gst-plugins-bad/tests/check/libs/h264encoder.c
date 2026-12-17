/* GStreamer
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

#include <gst/check/gstcheck.h>
#include <gst/check/gstharness.h>

#include "../../ext/vulkan/base/gsth264encoder.h"

#define GST_TYPE_TEST_H264_ENCODER (gst_test_h264_encoder_get_type())
G_DECLARE_FINAL_TYPE (GstTestH264Encoder, gst_test_h264_encoder, GST,
    TEST_H264_ENCODER, GstH264Encoder);

struct _GstTestH264Encoder
{
  GstH264Encoder parent;
};

G_DEFINE_TYPE (GstTestH264Encoder, gst_test_h264_encoder,
    GST_TYPE_H264_ENCODER);

static GstStaticPadTemplate sink_template = GST_STATIC_PAD_TEMPLATE ("sink",
    GST_PAD_SINK, GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("video/x-raw, format = (string) NV12"));

static GstStaticPadTemplate src_template = GST_STATIC_PAD_TEMPLATE ("src",
    GST_PAD_SRC, GST_PAD_ALWAYS,
    GST_STATIC_CAPS ("video/x-h264, profile = (string) high"));

/* slice types in encoding order */
static GstH264SliceType slice_types[64];
static guint num_encoded;
static guint max_num_refs_list0 = 2;
static guint max_num_refs_list1 = 1;

static GstH264SPS last_sps;
static guint num_parameters;
static gboolean downgrade_b_frames;

struct RefRecord
{
  guint num_list0;
  guint num_list1;
  gboolean flag_l0;
  gboolean flag_l1;
  guint8 n_mod_l0;
  guint8 n_mod_l1;
  guint8 active_l0_minus1;
  guint8 active_l1_minus1;
};
static struct RefRecord ref_records[64];
static guint num_ref_records;

static GstFlowReturn
gst_test_h264_encoder_new_sequence (GstH264Encoder * encoder,
    GstVideoCodecState * in_state, GstH264Profile profile,
    GstH264EncoderProfileVariant variant, GstH264Level * level)
{
  GstVideoCodecState *out_state;

  gst_h264_encoder_set_max_num_references (encoder, max_num_refs_list0,
      max_num_refs_list1);

  if (downgrade_b_frames)
    g_object_set (encoder, "b-frames", 0, "b-pyramid", FALSE, NULL);

  out_state = gst_video_encoder_set_output_state (GST_VIDEO_ENCODER (encoder),
      gst_caps_from_string ("video/x-h264, profile = (string) high"), in_state);
  gst_video_codec_state_unref (out_state);

  return GST_FLOW_OK;
}

static GstFlowReturn
gst_test_h264_encoder_new_parameters (GstH264Encoder * encoder,
    GstH264SPS * sps, GstH264PPS * pps)
{
  last_sps = *sps;
  num_parameters++;

  return GST_FLOW_OK;
}

static void
check_list_modification (GstH264SliceHdr * slice_hdr, GArray * list,
    gboolean is_asc)
{
  GstH264RefPicListModification *mods;
  guint list_num = list ? list->len : 0;
  guint8 flag, n_mod;
  gint pred;
  guint i;

  if (is_asc) {
    flag = slice_hdr->ref_pic_list_modification_flag_l1;
    n_mod = slice_hdr->n_ref_pic_list_modification_l1;
    mods = slice_hdr->ref_pic_list_modification_l1;
  } else {
    flag = slice_hdr->ref_pic_list_modification_flag_l0;
    n_mod = slice_hdr->n_ref_pic_list_modification_l0;
    mods = slice_hdr->ref_pic_list_modification_l0;
  }

  fail_unless (n_mod <= list_num + 1);
  if (!flag) {
    fail_unless_equals_int (n_mod, 0);
    return;
  }
  fail_unless (n_mod >= 2);

  pred = slice_hdr->frame_num;
  for (i = 0; i < n_mod - 1; i++) {
    GstH264EncoderFrame *frame = g_array_index (list, GstH264EncoderFrame *, i);
    gint pic_num;

    if (mods[i].modification_of_pic_nums_idc == 0) {
      pic_num = pred - mods[i].value.abs_diff_pic_num_minus1 - 1;
    } else {
      fail_unless_equals_int (mods[i].modification_of_pic_nums_idc, 1);
      pic_num = pred + mods[i].value.abs_diff_pic_num_minus1 + 1;
    }
    fail_unless_equals_int (pic_num, (gint) frame->gop_frame_num);
    pred = pic_num;
  }
  fail_unless_equals_int (mods[n_mod - 1].modification_of_pic_nums_idc, 3);
}

static GstFlowReturn
gst_test_h264_encoder_encode_frame (GstH264Encoder * encoder,
    GstVideoCodecFrame * frame, GstH264EncoderFrame * h264_frame,
    GstH264SliceHdr * slice_hdr, GArray * list0, GArray * list1)
{
  fail_unless (num_encoded < G_N_ELEMENTS (slice_types));
  slice_types[num_encoded++] = slice_hdr->type;

  check_list_modification (slice_hdr, list0, FALSE);
  check_list_modification (slice_hdr, list1, TRUE);
  if (num_ref_records < G_N_ELEMENTS (ref_records)) {
    struct RefRecord *rec = &ref_records[num_ref_records++];

    rec->num_list0 = list0 ? list0->len : 0;
    rec->num_list1 = list1 ? list1->len : 0;
    rec->flag_l0 = slice_hdr->ref_pic_list_modification_flag_l0;
    rec->flag_l1 = slice_hdr->ref_pic_list_modification_flag_l1;
    rec->n_mod_l0 = slice_hdr->n_ref_pic_list_modification_l0;
    rec->n_mod_l1 = slice_hdr->n_ref_pic_list_modification_l1;
    rec->active_l0_minus1 = slice_hdr->num_ref_idx_l0_active_minus1;
    rec->active_l1_minus1 = slice_hdr->num_ref_idx_l1_active_minus1;
  }

  frame->output_buffer = gst_buffer_new ();

  return GST_FLOW_OK;
}

static void
gst_test_h264_encoder_class_init (GstTestH264EncoderClass * klass)
{
  GstElementClass *element_class = GST_ELEMENT_CLASS (klass);
  GstH264EncoderClass *h264_class = GST_H264_ENCODER_CLASS (klass);

  gst_element_class_add_static_pad_template (element_class, &sink_template);
  gst_element_class_add_static_pad_template (element_class, &src_template);
  gst_element_class_set_static_metadata (element_class, "Test H.264 Encoder",
      "Codec/Encoder/Video", "Test wrapper for GstH264Encoder",
      "Stéphane Cerveau <scerveau@igalia.com>");

  h264_class->new_sequence = gst_test_h264_encoder_new_sequence;
  h264_class->new_parameters = gst_test_h264_encoder_new_parameters;
  h264_class->encode_frame = gst_test_h264_encoder_encode_frame;
}

static void
gst_test_h264_encoder_init (GstTestH264Encoder * self)
{
}

static GstHarness *
new_test_harness (void)
{
  GstElementFactory *factory = gst_element_factory_find ("testh264enc");

  if (factory) {
    gst_object_unref (factory);
  } else {
    fail_unless (gst_element_register (NULL, "testh264enc", GST_RANK_NONE,
            GST_TYPE_TEST_H264_ENCODER));
  }

  return gst_harness_new ("testh264enc");
}

static void
push_test_frame (GstHarness * h, guint frame_number)
{
  GstBuffer *buf = gst_harness_create_buffer (h, 320 * 240 * 3 / 2);

  GST_BUFFER_PTS (buf) = frame_number * GST_SECOND / 30;
  fail_unless_equals_int (gst_harness_push (h, buf), GST_FLOW_OK);
}

/* At EOS, the B frames of an incomplete mini-GOP are still waiting for their
 * backward reference, so the drain turns the last pending one into a P frame
 * and encodes the remaining ones as B frames referencing it. Only that last
 * frame shall be turned into P, whatever the number of drain iterations. */
GST_START_TEST (test_drain_incomplete_mini_gop)
{
  /* With 3 B frames per mini-GOP, B9 and B10 are pending at EOS: B10 becomes
   * P10 and B9 stays a B frame. Encoding order:
   * I0 P4 B1 B2 B3 P8 B5 B6 B7 P10 B9 */
  const GstH264SliceType expected[] = { GST_H264_I_SLICE, GST_H264_P_SLICE,
    GST_H264_B_SLICE, GST_H264_B_SLICE, GST_H264_B_SLICE, GST_H264_P_SLICE,
    GST_H264_B_SLICE, GST_H264_B_SLICE, GST_H264_B_SLICE, GST_H264_P_SLICE,
    GST_H264_B_SLICE
  };
  GstHarness *h;
  guint i;

  fail_unless (gst_element_register (NULL, "testh264enc", GST_RANK_NONE,
          GST_TYPE_TEST_H264_ENCODER));

  h = gst_harness_new ("testh264enc");
  g_object_set (h->element, "idr-period", 64, "b-frames", 3, "b-pyramid",
      FALSE, NULL);
  gst_harness_set_src_caps_str (h, "video/x-raw, format = (string) NV12, "
      "width = (int) 320, height = (int) 240, framerate = (fraction) 30/1");

  num_encoded = 0;
  for (i = 0; i < G_N_ELEMENTS (expected); i++) {
    GstBuffer *buf = gst_harness_create_buffer (h, 320 * 240 * 3 / 2);

    GST_BUFFER_PTS (buf) = i * GST_SECOND / 30;
    fail_unless_equals_int (gst_harness_push (h, buf), GST_FLOW_OK);
  }
  /* EOS drains the encoder: B9 and B10 are popped one per iteration */
  fail_unless (gst_harness_push_event (h, gst_event_new_eos ()));

  fail_unless_equals_int (num_encoded, G_N_ELEMENTS (expected));
  for (i = 0; i < num_encoded; i++) {
    fail_unless (slice_types[i] == expected[i],
        "Frame %u: slice type %d, expected %d", i, slice_types[i], expected[i]);
  }

  gst_harness_teardown (h);
}

GST_END_TEST;

GST_START_TEST (test_ref_list_modification_list1)
{
  GstHarness *h;
  guint i;
  gboolean found_list1_modification = FALSE;

  num_encoded = 0;
  num_ref_records = 0;
  max_num_refs_list0 = 4;
  max_num_refs_list1 = 2;

  h = new_test_harness ();
  g_object_set (h->element, "idr-period", 16, "b-frames", 3,
      "num-ref-frames", 6, "b-pyramid", TRUE, NULL);
  gst_harness_set_src_caps_str (h, "video/x-raw, format = (string) NV12, "
      "width = (int) 320, height = (int) 240, framerate = (fraction) 30/1");

  for (i = 0; i < 16; i++) {
    GstBuffer *buf = gst_harness_create_buffer (h, 320 * 240 * 3 / 2);

    GST_BUFFER_PTS (buf) = i * GST_SECOND / 30;
    fail_unless_equals_int (gst_harness_push (h, buf), GST_FLOW_OK);
  }
  fail_unless (gst_harness_push_event (h, gst_event_new_eos ()));

  fail_unless (num_ref_records > 0);
  for (i = 0; i < num_ref_records; i++) {
    struct RefRecord *rec = &ref_records[i];
    guint8 expected_l0 = rec->num_list0 > 0 ? rec->num_list0 - 1 : 0;
    guint8 expected_l1 = rec->num_list1 > 0 ? rec->num_list1 - 1 : 0;

    fail_unless_equals_int (rec->active_l0_minus1, expected_l0);
    fail_unless_equals_int (rec->active_l1_minus1, expected_l1);
    fail_unless (!rec->flag_l0 || rec->n_mod_l0 >= 2);
    fail_unless (rec->n_mod_l0 <= rec->num_list0 + 1);
    fail_unless (!rec->flag_l1 || rec->n_mod_l1 >= 2);
    fail_unless (rec->n_mod_l1 <= rec->num_list1 + 1);

    if (rec->flag_l1) {
      found_list1_modification = TRUE;
      /* The single active list1 entry still needs reordering relative to the
       * decoder's default list, so there is one modification plus the end
       * operation. */
      fail_unless_equals_int (rec->num_list1, 1);
      fail_unless_equals_int (rec->n_mod_l1, 2);
    }
  }
  fail_unless (found_list1_modification,
      "Expected a B frame whose list1 needs reordering");

  gst_harness_teardown (h);
  max_num_refs_list0 = 2;
  max_num_refs_list1 = 1;
}

GST_END_TEST;

GST_START_TEST (test_idr_period_one_lowers_b_frames)
{
  GstHarness *h;
  guint i;

  downgrade_b_frames = FALSE;
  num_parameters = 0;
  num_encoded = 0;

  h = new_test_harness ();
  g_object_set (h->element, "idr-period", 1, "b-frames", 3, "b-pyramid",
      TRUE, NULL);
  gst_harness_set_src_caps_str (h, "video/x-raw, format = (string) NV12, "
      "width = (int) 320, height = (int) 240, framerate = (fraction) 30/1");

  for (i = 0; i < 4; i++)
    push_test_frame (h, i);

  fail_unless_equals_int (gst_h264_encoder_get_num_b_frames (GST_H264_ENCODER
          (h->element)), 0);
  fail_unless_equals_int (num_encoded, 4);
  for (i = 0; i < 4; i++)
    fail_unless_equals_int (slice_types[i], GST_H264_I_SLICE);
  fail_unless_equals_int (last_sps.vui_parameters.num_reorder_frames, 0);

  gst_harness_teardown (h);
}

GST_END_TEST;

GST_START_TEST (test_b_pyramid_dpb_size)
{
  GstHarness *h;

  downgrade_b_frames = FALSE;
  num_parameters = 0;
  num_encoded = 0;

  max_num_refs_list0 = 16;
  h = new_test_harness ();
  g_object_set (h->element, "idr-period", 32, "b-frames", 3, "b-pyramid",
      TRUE, "num-ref-frames", 16, NULL);
  gst_harness_set_src_caps_str (h, "video/x-raw, format = (string) NV12, "
      "width = (int) 320, height = (int) 240, framerate = (fraction) 30/1");

  push_test_frame (h, 0);

  fail_unless_equals_int (last_sps.num_ref_frames, 3);
  fail_unless_equals_int (last_sps.vui_parameters.max_dec_frame_buffering, 4);

  gst_harness_teardown (h);
  max_num_refs_list0 = 2;
}

GST_END_TEST;

static Suite *
gsth264encoder_suite (void)
{
  Suite *s = suite_create ("gsth264encoder");
  TCase *tc_chain = tcase_create ("general");

  suite_add_tcase (s, tc_chain);
  tcase_add_test (tc_chain, test_drain_incomplete_mini_gop);
  tcase_add_test (tc_chain, test_ref_list_modification_list1);
  tcase_add_test (tc_chain, test_idr_period_one_lowers_b_frames);
  tcase_add_test (tc_chain, test_b_pyramid_dpb_size);

  return s;
}

GST_CHECK_MAIN (gsth264encoder);

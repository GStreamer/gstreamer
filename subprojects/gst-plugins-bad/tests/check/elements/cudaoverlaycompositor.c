/* GStreamer
 * Copyright (C) 2026 Nirbheek Chauhan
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

#include <gst/base/gstbasetransform.h>
#include <gst/check/gstcheck.h>
#include <gst/check/gstharness.h>
#include <gst/cuda/gstcuda.h>
#include <gst/video/video.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static GstBuffer *
make_solid_rgba_buffer (guint width, guint height,
    guint8 r, guint8 g, guint8 b, guint8 a)
{
  GstVideoInfo info;
  GstVideoFrame frame;
  GstBuffer *buf;
  guint x, y;

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, width, height);
  buf = gst_buffer_new_allocate (NULL, info.size, NULL);
  fail_unless (gst_video_frame_map (&frame, &info, buf, GST_MAP_WRITE));

  for (y = 0; y < height; y++) {
    guint8 *row = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    for (x = 0; x < width; x++) {
      row[x * 4 + 0] = r;
      row[x * 4 + 1] = g;
      row[x * 4 + 2] = b;
      row[x * 4 + 3] = a;
    }
  }

  gst_video_frame_unmap (&frame);
  return buf;
}

static GstBuffer *
make_solid_nv12_buffer (guint width, guint height,
    guint8 y_val, guint8 u_val, guint8 v_val)
{
  GstVideoInfo info;
  GstVideoFrame frame;
  GstBuffer *buf;
  guint x, y;

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_NV12, width, height);
  buf = gst_buffer_new_allocate (NULL, info.size, NULL);
  fail_unless (gst_video_frame_map (&frame, &info, buf, GST_MAP_WRITE));

  for (y = 0; y < height; y++) {
    guint8 *row = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    memset (row, y_val, width);
  }

  for (y = 0; y < height / 2; y++) {
    guint8 *row = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 1) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 1);
    for (x = 0; x < width / 2; x++) {
      row[x * 2 + 0] = u_val;
      row[x * 2 + 1] = v_val;
    }
  }

  gst_video_frame_unmap (&frame);
  return buf;
}

/* Creates an overlay rectangle in GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB.
 * When half_transparent is TRUE, the right half has alpha=0 so we can verify
 * that transparent pixels inside the bounding box leave destination untouched. */
static GstVideoOverlayRectangle *
make_overlay_rect (gint render_x, gint render_y, guint render_w, guint render_h,
    guint src_w, guint src_h, guint8 r, guint8 g, guint8 b, guint8 a,
    GstVideoOverlayFormatFlags flags, gfloat global_alpha,
    gboolean half_transparent)
{
  GstVideoInfo info;
  GstVideoFrame frame;
  GstBuffer *pixels;
  GstVideoOverlayRectangle *rect;
  guint x, y;

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB,
      src_w, src_h);
  pixels = gst_buffer_new_allocate (NULL, info.size, NULL);
  gst_buffer_add_video_meta (pixels, GST_VIDEO_FRAME_FLAG_NONE,
      GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB, src_w, src_h);

  fail_unless (gst_video_frame_map (&frame, &info, pixels, GST_MAP_WRITE));
  for (y = 0; y < src_h; y++) {
    guint8 *row = (guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    for (x = 0; x < src_w; x++) {
      gboolean transparent = half_transparent && (x >= src_w / 2);
      guint8 pa = transparent ? 0 : a;
      guint8 pr = transparent ? 0 : r;
      guint8 pg = transparent ? 0 : g;
      guint8 pb = transparent ? 0 : b;

      /* Native-endian 32-bit ARGB word matches
       * GST_VIDEO_OVERLAY_COMPOSITION_FORMAT_RGB (BGRA on LE, ARGB on BE). */
      ((guint32 *) row)[x] = ((guint32) pa << 24) | ((guint32) pr << 16) |
          ((guint32) pg << 8) | (guint32) pb;
    }
  }
  gst_video_frame_unmap (&frame);

  rect = gst_video_overlay_rectangle_new_raw (pixels,
      render_x, render_y, render_w, render_h, flags);
  fail_unless (rect != NULL);
  if (global_alpha != 1.0f)
    gst_video_overlay_rectangle_set_global_alpha (rect, global_alpha);
  gst_buffer_unref (pixels);

  return rect;
}

static GstBuffer *
upload_to_cuda (GstCudaContext * ctx, GstVideoFormat fmt,
    guint width, guint height, GstBuffer * sys_buf, gboolean readonly)
{
  GstVideoInfo info, cuda_info;
  GstMemory *mem;
  GstCudaMemory *cmem;
  GstBuffer *cuda_buf;
  GstVideoFrame src_frame, dst_frame;

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, fmt, width, height);

  mem = gst_cuda_allocator_alloc (NULL, ctx, NULL, &info);
  fail_unless (mem != NULL);
  cmem = GST_CUDA_MEMORY_CAST (mem);
  cuda_info = cmem->info;

  cuda_buf = gst_buffer_new ();
  gst_buffer_append_memory (cuda_buf, mem);
  gst_buffer_add_video_meta_full (cuda_buf, GST_VIDEO_FRAME_FLAG_NONE, fmt,
      width, height, GST_VIDEO_INFO_N_PLANES (&cuda_info),
      cuda_info.offset, cuda_info.stride);

  fail_unless (gst_video_frame_map (&src_frame, &info, sys_buf, GST_MAP_READ));
  fail_unless (gst_video_frame_map (&dst_frame, &cuda_info, cuda_buf,
          GST_MAP_WRITE));
  fail_unless (gst_video_frame_copy (&dst_frame, &src_frame));
  gst_video_frame_unmap (&dst_frame);
  gst_video_frame_unmap (&src_frame);

  if (readonly)
    GST_MINI_OBJECT_FLAG_SET (mem, GST_MEMORY_FLAG_READONLY);

  return cuda_buf;
}

static void
assert_rgba_pixel_near (GstVideoFrame * frame, guint x, guint y,
    guint8 er, guint8 eg, guint8 eb, guint8 ea, gint tol)
{
  const guint8 *p = (const guint8 *) GST_VIDEO_FRAME_PLANE_DATA (frame, 0) +
      y * GST_VIDEO_FRAME_PLANE_STRIDE (frame, 0) + x * 4;
  fail_unless (abs ((gint) p[0] - (gint) er) <= tol &&
      abs ((gint) p[1] - (gint) eg) <= tol &&
      abs ((gint) p[2] - (gint) eb) <= tol &&
      abs ((gint) p[3] - (gint) ea) <= tol,
      "pixel (%u,%u) got (%u,%u,%u,%u) expected (%u,%u,%u,%u) +/- %d",
      x, y, p[0], p[1], p[2], p[3], er, eg, eb, ea, tol);
}

static GstHarness *
make_bin_harness (const gchar * pipeline_desc)
{
  GstElement *bin, *first, *last;
  GstPad *sinkpad, *srcpad;
  GstHarness *h;
  GError *err = NULL;

  bin = gst_parse_bin_from_description (pipeline_desc, FALSE, &err);
  fail_unless (bin != NULL, "Failed to parse '%s': %s", pipeline_desc,
      err ? err->message : "unknown");
  g_clear_error (&err);

  first = gst_bin_get_by_name (GST_BIN (bin), "in");
  last = gst_bin_get_by_name (GST_BIN (bin), "out");
  fail_unless (first != NULL && last != NULL);

  sinkpad = gst_element_get_static_pad (first, "sink");
  srcpad = gst_element_get_static_pad (last, "src");
  fail_unless (sinkpad != NULL && srcpad != NULL);

  fail_unless (gst_element_add_pad (bin, gst_ghost_pad_new ("sink", sinkpad)));
  fail_unless (gst_element_add_pad (bin, gst_ghost_pad_new ("src", srcpad)));

  gst_object_unref (sinkpad);
  gst_object_unref (srcpad);
  gst_object_unref (first);
  gst_object_unref (last);

  h = gst_harness_new_with_element (bin, "sink", "src");
  gst_object_unref (bin);
  return h;
}

GST_START_TEST (test_textoverlay_nv12)
{
  GstElement *textoverlay;
  GstHarness *h;
  GstCaps *to_src_caps, *ov_src_caps;
  GstCapsFeatures *to_feats, *ov_feats;
  GstElement *to_elem, *ov_elem;
  GstPad *to_src, *ov_src;
  GstVideoInfo info;
  GstVideoFrame frame;
  GstBuffer *in, *out;
  guint bright_pixels = 0;
  guint x, y;

  textoverlay = gst_element_factory_make ("textoverlay", NULL);
  if (!textoverlay) {
    gst_println ("Skip test_textoverlay_nv12: textoverlay unavailable");
    return;
  }
  gst_object_unref (textoverlay);

  h = make_bin_harness
      ("cudaupload name=in ! textoverlay name=to text=\"CUDA\" valignment=top "
      "halignment=left font-desc=\"Sans, 24\" ! cudaoverlaycompositor name=ov ! "
      "cudadownload name=out");
  fail_unless (h != NULL);

  gst_harness_set_src_caps_str (h,
      "video/x-raw,format=NV12,width=320,height=160,framerate=30/1,"
      "pixel-aspect-ratio=1/1");

  in = make_solid_nv12_buffer (320, 160, 16, 128, 128);
  GST_BUFFER_PTS (in) = 0;
  GST_BUFFER_DURATION (in) = GST_SECOND / 30;
  out = gst_harness_push_and_pull (h, in);
  fail_unless (out != NULL);

  /* Verify caps negotiation: textoverlay emitted overlay meta on CUDA memory,
   * and cudaoverlaycompositor flattened it so downstream got plain CUDA memory. */
  to_elem = gst_bin_get_by_name (GST_BIN (h->element), "to");
  ov_elem = gst_bin_get_by_name (GST_BIN (h->element), "ov");
  fail_unless (to_elem != NULL && ov_elem != NULL);

  to_src = gst_element_get_static_pad (to_elem, "src");
  ov_src = gst_element_get_static_pad (ov_elem, "src");
  to_src_caps = gst_pad_get_current_caps (to_src);
  ov_src_caps = gst_pad_get_current_caps (ov_src);
  fail_unless (to_src_caps != NULL && ov_src_caps != NULL);

  to_feats = gst_caps_get_features (to_src_caps, 0);
  ov_feats = gst_caps_get_features (ov_src_caps, 0);
  fail_unless (gst_caps_features_contains (to_feats,
          GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY));
  fail_unless (gst_caps_features_contains (to_feats,
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION));
  fail_unless (gst_caps_features_contains (ov_feats,
          GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY));
  fail_if (gst_caps_features_contains (ov_feats,
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION));

  /* Output buffer must not carry stale overlay meta */
  fail_unless (gst_buffer_get_video_overlay_composition_meta (out) == NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_NV12, 320, 160);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));

  /* Top-left region must contain rendered white text pixels */
  for (y = 0; y < 80; y++) {
    const guint8 *row =
        (const guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    for (x = 0; x < 200; x++) {
      if (row[x] > 180)
        bright_pixels++;
    }
  }
  fail_unless (bright_pixels > 50,
      "Expected rendered text pixels in top-left, found %u", bright_pixels);

  /* Bottom-right background must remain untouched */
  for (y = 120; y < 160; y++) {
    const guint8 *row =
        (const guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    for (x = 240; x < 320; x++)
      fail_unless_equals_int (row[x], 16);
  }

  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  /* Push a second frame to exercise the overlay rectangle cache hit path */
  in = make_solid_nv12_buffer (320, 160, 16, 128, 128);
  GST_BUFFER_PTS (in) = GST_SECOND / 30;
  GST_BUFFER_DURATION (in) = GST_SECOND / 30;
  out = gst_harness_push_and_pull (h, in);
  fail_unless (out != NULL);
  fail_unless (gst_buffer_get_video_overlay_composition_meta (out) == NULL);
  gst_buffer_unref (out);

  gst_caps_unref (to_src_caps);
  gst_caps_unref (ov_src_caps);
  gst_object_unref (to_src);
  gst_object_unref (ov_src);
  gst_object_unref (to_elem);
  gst_object_unref (ov_elem);
  gst_harness_teardown (h);
}

GST_END_TEST;

GST_START_TEST (test_alpha_modes_rgba)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoOverlayRectangle *r_straight, *r_premul, *r_global;
  GstVideoOverlayComposition *comp;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new_parse ("cudaoverlaycompositor ! cudadownload");
  fail_unless (h != NULL);
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory,meta:GstVideoOverlayComposition),"
      "format=RGBA,width=64,height=64,framerate=30/1");

  /* Background: solid (29, 40, 200, 255) — 29 specifically checks that
   * transparent pixels (alpha=0) do not suffer float truncation drift! */
  sys_in = make_solid_rgba_buffer (64, 64, 29, 40, 200, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 64, 64, sys_in, FALSE);
  gst_buffer_unref (sys_in);

  /* 1) Straight alpha: red (255, 0, 0) at alpha=128 (~0.502), right half transparent */
  r_straight = make_overlay_rect (4, 4, 16, 16, 16, 16,
      255, 0, 0, 128, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, TRUE);
  /* 2) Premultiplied alpha: straight green (0, 255, 0) at alpha=128 => premul (0, 128, 0, 128) */
  r_premul = make_overlay_rect (24, 4, 16, 16, 16, 16,
      0, 128, 0, 128, GST_VIDEO_OVERLAY_FORMAT_FLAG_PREMULTIPLIED_ALPHA, 1.0f,
      TRUE);
  /* 3) Premultiplied opaque white (255, 255, 255, 255) with global_alpha = 0.5 */
  r_global = make_overlay_rect (4, 28, 16, 16, 16, 16,
      255, 255, 255, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_PREMULTIPLIED_ALPHA,
      0.5f, FALSE);

  comp = gst_video_overlay_composition_new (r_straight);
  gst_video_overlay_composition_add_rectangle (comp, r_premul);
  gst_video_overlay_composition_add_rectangle (comp, r_global);
  gst_video_overlay_rectangle_unref (r_straight);
  gst_video_overlay_rectangle_unref (r_premul);
  gst_video_overlay_rectangle_unref (r_global);

  gst_buffer_add_video_overlay_composition_meta (cuda_in, comp);
  gst_video_overlay_composition_unref (comp);

  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);
  fail_unless (gst_buffer_get_video_overlay_composition_meta (out) == NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 64, 64);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));

  /* Straight alpha left half: 0.502*(255,0,0) + 0.498*(29,40,200) ~= (142, 20, 100, 255) */
  assert_rgba_pixel_near (&frame, 8, 10, 142, 20, 100, 255, 3);
  /* Straight alpha right half (alpha=0): MUST be bit-exact (29, 40, 200, 255) */
  assert_rgba_pixel_near (&frame, 16, 10, 29, 40, 200, 255, 0);

  /* Premultiplied alpha left half: 0.502*(0,255,0) + 0.498*(29,40,200) ~= (14, 148, 100, 255) */
  assert_rgba_pixel_near (&frame, 28, 10, 14, 148, 100, 255, 3);
  /* Premultiplied alpha right half (alpha=0): bit-exact */
  assert_rgba_pixel_near (&frame, 36, 10, 29, 40, 200, 255, 0);

  /* Global alpha 0.5 white over (29, 40, 200): 0.5*(255,255,255) + 0.5*(29,40,200) = (142, 147, 227, 255) */
  assert_rgba_pixel_near (&frame, 10, 34, 142, 147, 227, 255, 3);

  /* Untouched corner */
  assert_rgba_pixel_near (&frame, 60, 60, 29, 40, 200, 255, 0);

  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);
  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_clipping_and_scaling)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoOverlayRectangle *r_tl, *r_br, *r_off, *r_scaled;
  GstVideoOverlayComposition *comp;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new_parse ("cudaoverlaycompositor ! cudadownload");
  fail_unless (h != NULL);
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory,meta:GstVideoOverlayComposition),"
      "format=RGBA,width=64,height=64,framerate=30/1");

  sys_in = make_solid_rgba_buffer (64, 64, 10, 20, 30, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 64, 64, sys_in, FALSE);
  gst_buffer_unref (sys_in);

  /* Partially off top-left: [-8, 8) x [-8, 8) => visible [0, 8) x [0, 8) */
  r_tl = make_overlay_rect (-8, -8, 16, 16, 16, 16,
      255, 0, 0, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  /* Partially off bottom-right: [56, 72) x [56, 72) => visible [56, 64) x [56, 64) */
  r_br = make_overlay_rect (56, 56, 16, 16, 16, 16,
      0, 255, 0, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  /* Completely off-screen */
  r_off = make_overlay_rect (-50, -50, 16, 16, 16, 16,
      255, 255, 0, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  /* Scaled 4x4 -> 16x16 at (20, 20) */
  r_scaled = make_overlay_rect (20, 20, 16, 16, 4, 4,
      0, 0, 255, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);

  comp = gst_video_overlay_composition_new (r_tl);
  gst_video_overlay_composition_add_rectangle (comp, r_br);
  gst_video_overlay_composition_add_rectangle (comp, r_off);
  gst_video_overlay_composition_add_rectangle (comp, r_scaled);
  gst_video_overlay_rectangle_unref (r_tl);
  gst_video_overlay_rectangle_unref (r_br);
  gst_video_overlay_rectangle_unref (r_off);
  gst_video_overlay_rectangle_unref (r_scaled);

  gst_buffer_add_video_overlay_composition_meta (cuda_in, comp);
  gst_video_overlay_composition_unref (comp);

  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 64, 64);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));

  assert_rgba_pixel_near (&frame, 0, 0, 255, 0, 0, 255, 1);
  assert_rgba_pixel_near (&frame, 7, 7, 255, 0, 0, 255, 1);
  assert_rgba_pixel_near (&frame, 8, 8, 10, 20, 30, 255, 0);

  assert_rgba_pixel_near (&frame, 56, 56, 0, 255, 0, 255, 1);
  assert_rgba_pixel_near (&frame, 63, 63, 0, 255, 0, 255, 1);
  assert_rgba_pixel_near (&frame, 55, 55, 10, 20, 30, 255, 0);

  assert_rgba_pixel_near (&frame, 28, 28, 0, 0, 255, 255, 1);
  assert_rgba_pixel_near (&frame, 19, 19, 10, 20, 30, 255, 0);

  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);
  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_readonly_buffer_fallback)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoOverlayRectangle *rect;
  GstVideoOverlayComposition *comp;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new_parse ("cudaoverlaycompositor ! cudadownload");
  fail_unless (h != NULL);
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory,meta:GstVideoOverlayComposition),"
      "format=RGBA,width=64,height=64,framerate=30/1");

  sys_in = make_solid_rgba_buffer (64, 64, 10, 20, 30, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 64, 64, sys_in, TRUE);
  gst_buffer_unref (sys_in);

  rect = make_overlay_rect (10, 10, 20, 20, 20, 20,
      200, 100, 50, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  comp = gst_video_overlay_composition_new (rect);
  gst_video_overlay_rectangle_unref (rect);
  gst_buffer_add_video_overlay_composition_meta (cuda_in, comp);
  gst_video_overlay_composition_unref (comp);

  /* Hold an extra ref to inspect original read-only CUDA buffer afterwards */
  gst_buffer_ref (cuda_in);
  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);

  /* Output must have the overlay blended */
  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 64, 64);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 15, 15, 200, 100, 50, 255, 1);
  assert_rgba_pixel_near (&frame, 5, 5, 10, 20, 30, 255, 0);
  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  /* Original read-only input buffer must remain completely unmodified */
  fail_unless (gst_video_frame_map (&frame, &info, cuda_in, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 15, 15, 10, 20, 30, 255, 0);
  gst_video_frame_unmap (&frame);
  gst_buffer_unref (cuda_in);

  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_passthrough_downstream_supports_meta)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstElement *ov;
  GstBufferPool *pool;
  GstContext *cuda_ctx;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoOverlayRectangle *rect;
  GstVideoOverlayComposition *comp;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new_parse
      ("cudaoverlaycompositor name=ov ! capsfilter caps=\"video/x-raw(memory:CUDAMemory,"
      "meta:GstVideoOverlayComposition)\"");
  fail_unless (h != NULL);
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory,meta:GstVideoOverlayComposition),"
      "format=RGBA,width=32,height=32,framerate=30/1");

  sys_in = make_solid_rgba_buffer (32, 32, 10, 20, 30, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 32, 32, sys_in, FALSE);
  gst_buffer_unref (sys_in);

  rect = make_overlay_rect (0, 0, 16, 16, 16, 16,
      255, 255, 255, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  comp = gst_video_overlay_composition_new (rect);
  gst_video_overlay_rectangle_unref (rect);
  gst_buffer_add_video_overlay_composition_meta (cuda_in, comp);
  gst_video_overlay_composition_unref (comp);

  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);

  /* Must be in true passthrough with zero CUDA resources allocated */
  ov = gst_bin_get_by_name (GST_BIN (h->element), "ov");
  fail_unless (ov != NULL);
  fail_unless (gst_base_transform_is_passthrough (GST_BASE_TRANSFORM (ov)));
  pool = gst_base_transform_get_buffer_pool (GST_BASE_TRANSFORM (ov));
  fail_unless (pool == NULL);
  cuda_ctx = gst_element_get_context (ov, GST_CUDA_CONTEXT_TYPE);
  fail_unless (cuda_ctx == NULL);
  gst_object_unref (ov);

  /* Meta must be preserved and pixels untouched */
  fail_unless (gst_buffer_get_video_overlay_composition_meta (out) != NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 32, 32);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 4, 4, 10, 20, 30, 255, 0);
  gst_video_frame_unmap (&frame);

  gst_buffer_unref (out);
  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_passthrough_without_overlay)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstElement *ov;
  GstBufferPool *pool;
  GstContext *cuda_ctx;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new ("cudaoverlaycompositor");
  fail_unless (h != NULL);
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory),format=RGBA,width=32,height=32,"
      "framerate=30/1");

  sys_in = make_solid_rgba_buffer (32, 32, 11, 22, 33, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 32, 32, sys_in, FALSE);
  gst_buffer_unref (sys_in);

  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);
  fail_unless (out == cuda_in);

  /* Must be in true passthrough with zero CUDA resources allocated */
  ov = h->element;
  fail_unless (gst_base_transform_is_passthrough (GST_BASE_TRANSFORM (ov)));
  pool = gst_base_transform_get_buffer_pool (GST_BASE_TRANSFORM (ov));
  fail_unless (pool == NULL);
  cuda_ctx = gst_element_get_context (ov, GST_CUDA_CONTEXT_TYPE);
  fail_unless (cuda_ctx == NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 32, 32);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 10, 10, 11, 22, 33, 255, 0);
  gst_video_frame_unmap (&frame);

  gst_buffer_unref (out);
  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_passthrough_renegotiation)
{
  GstCudaContext *ctx;
  GstHarness *h;
  GstElement *ov;
  GstBufferPool *pool;
  GstBuffer *sys_in, *cuda_in, *out;
  GstVideoOverlayRectangle *rect;
  GstVideoOverlayComposition *comp;
  GstVideoInfo info;
  GstVideoFrame frame;

  ctx = gst_cuda_context_new (0);
  fail_unless (ctx != NULL);

  h = gst_harness_new_parse ("cudaoverlaycompositor name=ov ! cudadownload");
  fail_unless (h != NULL);
  ov = gst_bin_get_by_name (GST_BIN (h->element), "ov");
  fail_unless (ov != NULL);

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_RGBA, 32, 32);

  /* 1) Start in passthrough (no overlay meta in caps) */
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory),format=RGBA,width=32,height=32,"
      "framerate=30/1");
  sys_in = make_solid_rgba_buffer (32, 32, 10, 20, 30, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 32, 32, sys_in, FALSE);
  gst_buffer_unref (sys_in);
  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);
  fail_unless (gst_base_transform_is_passthrough (GST_BASE_TRANSFORM (ov)));
  pool = gst_base_transform_get_buffer_pool (GST_BASE_TRANSFORM (ov));
  fail_unless (pool == NULL);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 4, 4, 10, 20, 30, 255, 0);
  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  /* 2) Renegotiate to active blending (overlay meta in sink caps) */
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory,meta:GstVideoOverlayComposition),"
      "format=RGBA,width=32,height=32,framerate=30/1");
  sys_in = make_solid_rgba_buffer (32, 32, 10, 20, 30, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 32, 32, sys_in, FALSE);
  gst_buffer_unref (sys_in);
  rect = make_overlay_rect (0, 0, 16, 16, 16, 16,
      255, 0, 0, 255, GST_VIDEO_OVERLAY_FORMAT_FLAG_NONE, 1.0f, FALSE);
  comp = gst_video_overlay_composition_new (rect);
  gst_video_overlay_rectangle_unref (rect);
  gst_buffer_add_video_overlay_composition_meta (cuda_in, comp);
  gst_video_overlay_composition_unref (comp);

  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);
  fail_if (gst_base_transform_is_passthrough (GST_BASE_TRANSFORM (ov)));
  fail_unless (gst_buffer_get_video_overlay_composition_meta (out) == NULL);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 4, 4, 255, 0, 0, 255, 2);
  assert_rgba_pixel_near (&frame, 24, 24, 10, 20, 30, 255, 0);
  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  /* 3) Renegotiate back to passthrough; pool must be released */
  gst_harness_set_src_caps_str (h,
      "video/x-raw(memory:CUDAMemory),format=RGBA,width=32,height=32,"
      "framerate=30/1");
  sys_in = make_solid_rgba_buffer (32, 32, 40, 50, 60, 255);
  cuda_in = upload_to_cuda (ctx, GST_VIDEO_FORMAT_RGBA, 32, 32, sys_in, FALSE);
  gst_buffer_unref (sys_in);
  out = gst_harness_push_and_pull (h, cuda_in);
  fail_unless (out != NULL);
  fail_unless (gst_base_transform_is_passthrough (GST_BASE_TRANSFORM (ov)));
  pool = gst_base_transform_get_buffer_pool (GST_BASE_TRANSFORM (ov));
  fail_unless (pool == NULL);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));
  assert_rgba_pixel_near (&frame, 4, 4, 40, 50, 60, 255, 0);
  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  gst_object_unref (ov);
  gst_harness_teardown (h);
  gst_object_unref (ctx);
}

GST_END_TEST;

GST_START_TEST (test_nvdec_textoverlay_cudaoverlaycompositor_nvenc)
{
  GstElement *enc, *dec, *to, *parse;
  GstHarness *h;
  GstBuffer *in, *out;
  GstElement *to_elem, *ov_elem;
  GstPad *to_src, *ov_src;
  GstCaps *to_caps, *ov_caps;
  GstVideoInfo info;
  GstVideoFrame frame;
  guint i, x, y, bright_pixels = 0;

  enc = gst_element_factory_make ("nvh264enc", NULL);
  dec = gst_element_factory_make ("nvh264dec", NULL);
  to = gst_element_factory_make ("textoverlay", NULL);
  parse = gst_element_factory_make ("h264parse", NULL);
  if (!enc || !dec || !to || !parse) {
    gst_println
        ("Skip test_nvdec_textoverlay_cudaoverlaycompositor_nvenc: missing elements");
    gst_clear_object (&enc);
    gst_clear_object (&dec);
    gst_clear_object (&to);
    gst_clear_object (&parse);
    return;
  }
  gst_object_unref (enc);
  gst_object_unref (dec);
  gst_object_unref (to);
  gst_object_unref (parse);

  h = make_bin_harness
      ("cudaupload name=in ! nvh264enc ! h264parse ! nvh264dec ! "
      "textoverlay name=to text=\"2026-11-30\" valignment=bottom "
      "halignment=left font-desc=\"Sans, 18\" ! cudaoverlaycompositor name=ov ! "
      "nvh264enc ! h264parse ! nvh264dec ! cudadownload name=out");
  fail_unless (h != NULL);

  gst_harness_set_src_caps_str (h,
      "video/x-raw,format=NV12,width=320,height=240,framerate=30/1,"
      "pixel-aspect-ratio=1/1");

  for (i = 0; i < 6; i++) {
    in = make_solid_nv12_buffer (320, 240, 16, 128, 128);
    GST_BUFFER_PTS (in) = i * (GST_SECOND / 30);
    GST_BUFFER_DURATION (in) = GST_SECOND / 30;
    fail_unless_equals_int (gst_harness_push (h, in), GST_FLOW_OK);
  }
  fail_unless (gst_harness_push_event (h, gst_event_new_eos ()));

  out = gst_harness_pull (h);
  fail_unless (out != NULL);

  to_elem = gst_bin_get_by_name (GST_BIN (h->element), "to");
  ov_elem = gst_bin_get_by_name (GST_BIN (h->element), "ov");
  to_src = gst_element_get_static_pad (to_elem, "src");
  ov_src = gst_element_get_static_pad (ov_elem, "src");
  to_caps = gst_pad_get_current_caps (to_src);
  ov_caps = gst_pad_get_current_caps (ov_src);
  fail_unless (to_caps != NULL && ov_caps != NULL);

  fail_unless (gst_caps_features_contains (gst_caps_get_features (to_caps, 0),
          GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY));
  fail_unless (gst_caps_features_contains (gst_caps_get_features (to_caps, 0),
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION));
  fail_unless (gst_caps_features_contains (gst_caps_get_features (ov_caps, 0),
          GST_CAPS_FEATURE_MEMORY_CUDA_MEMORY));
  fail_if (gst_caps_features_contains (gst_caps_get_features (ov_caps, 0),
          GST_CAPS_FEATURE_META_GST_VIDEO_OVERLAY_COMPOSITION));

  gst_video_info_init (&info);
  gst_video_info_set_format (&info, GST_VIDEO_FORMAT_NV12, 320, 240);
  fail_unless (gst_video_frame_map (&frame, &info, out, GST_MAP_READ));

  /* Bottom-left region must contain the encoded & decoded timestamp text */
  for (y = 180; y < 240; y++) {
    const guint8 *row =
        (const guint8 *) GST_VIDEO_FRAME_PLANE_DATA (&frame, 0) +
        y * GST_VIDEO_FRAME_PLANE_STRIDE (&frame, 0);
    for (x = 0; x < 240; x++) {
      if (row[x] > 150)
        bright_pixels++;
    }
  }
  fail_unless (bright_pixels > 50,
      "Expected rendered timestamp in bottom-left after transcode, found %u",
      bright_pixels);

  gst_video_frame_unmap (&frame);
  gst_buffer_unref (out);

  gst_caps_unref (to_caps);
  gst_caps_unref (ov_caps);
  gst_object_unref (to_src);
  gst_object_unref (ov_src);
  gst_object_unref (to_elem);
  gst_object_unref (ov_elem);
  gst_harness_teardown (h);
}

GST_END_TEST;

static Suite *
cudaoverlaycompositor_suite (void)
{
  Suite *s = suite_create ("cudaoverlaycompositor");
  TCase *tc = tcase_create ("general");
  GstElement *ov = gst_element_factory_make ("cudaoverlaycompositor", NULL);

  suite_add_tcase (s, tc);
  tcase_set_timeout (tc, 120);

  if (!ov) {
    gst_println
        ("Skip cudaoverlaycompositor tests: cudaoverlaycompositor element unavailable");
    return s;
  }
  gst_object_unref (ov);

  tcase_add_test (tc, test_textoverlay_nv12);
  tcase_add_test (tc, test_alpha_modes_rgba);
  tcase_add_test (tc, test_clipping_and_scaling);
  tcase_add_test (tc, test_readonly_buffer_fallback);
  tcase_add_test (tc, test_passthrough_downstream_supports_meta);
  tcase_add_test (tc, test_passthrough_without_overlay);
  tcase_add_test (tc, test_passthrough_renegotiation);
  tcase_add_test (tc, test_nvdec_textoverlay_cudaoverlaycompositor_nvenc);

  return s;
}

GST_CHECK_MAIN_NOFORK (cudaoverlaycompositor);

/* GStreamer
 * Copyright (C) 2010, 2013 Ole André Vadla Ravnås <oleavr@soundrop.com>
 * Copyright (C) 2012, 2013 Alessandro Decina <alessandro.d@gmail.com>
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

#ifndef _GST_VTDEC_H_
#define _GST_VTDEC_H_

#include <gst/base/gstqueuearray.h>
#include <gst/video/video.h>
#include <gst/video/gstvideodecoder.h>
#include <TargetConditionals.h>
#include <CoreMedia/CoreMedia.h>
#include <VideoToolbox/VideoToolbox.h>
#include "videotexturecache.h"
#ifdef HAVE_GST_GL
#include "glcontexthelper.h"
#endif
#ifdef APPLEMEDIA_MOLTENVK
#include <gst/vulkan/vulkan.h>
#endif

G_BEGIN_DECLS

#define GST_TYPE_VTDEC   (gst_vtdec_get_type())
#define GST_VTDEC(obj)   (G_TYPE_CHECK_INSTANCE_CAST((obj),GST_TYPE_VTDEC,GstVtdec))
#define GST_VTDEC_CLASS(klass)   (G_TYPE_CHECK_CLASS_CAST((klass),GST_TYPE_VTDEC,GstVtdecClass))
#define GST_IS_VTDEC(obj)   (G_TYPE_CHECK_INSTANCE_TYPE((obj),GST_TYPE_VTDEC))
#define GST_IS_VTDEC_CLASS(obj)   (G_TYPE_CHECK_CLASS_TYPE((klass),GST_TYPE_VTDEC))
#define GST_VTDEC_GET_CLASS(obj) (G_TYPE_INSTANCE_GET_CLASS((obj),GST_TYPE_VTDEC,GstVtdecClass))

typedef struct _GstVtdec GstVtdec;
typedef struct _GstVtdecClass GstVtdecClass;

#define GST_VTDEC_REORDER_QUEUE_MAX_SIZE 16

struct _GstVtdec
{
  GstVideoDecoder base_vtdec;
  GstVideoCodecState *input_state;
  GstVideoInfo video_info;
  CMFormatDescriptionRef format_description;
  VTDecompressionSessionRef session;
  GstVideoTextureCache *texture_cache;
#ifdef HAVE_GST_GL
  GstGLContextHelper *ctxh;
#endif

  GstVecDeque *reorder_queue;
  gint reorder_queue_size;
  GMutex queue_mutex;
  GCond queue_cond;

  /* protected by queue_mutex */
  gboolean is_flushing;
  gboolean is_draining;
  gboolean pause_task;

  /* protected by the STREAM_LOCK */
  GstFlowReturn downstream_ret;

  /* access via g_atomic_int_* */
  gboolean require_reset;

#ifdef APPLEMEDIA_MOLTENVK
  GstVulkanInstance *instance;
  GstVulkanDevice *device;
#endif

  gboolean av1_needs_sequence_header;  /* TRUE if we need to wait for sequence header OBU before creating session */
  GstBuffer *av1_sequence_header_obu;  /* Store the sequence header OBU for format description */

  GstBuffer *vp9_vpcc;

  gboolean jpeg_software;
  CMVideoCodecType cm_format;
};

struct _GstVtdecClass
{
  GstVideoDecoderClass base_vtdec_class;

  CMVideoCodecType cm_format;
  gboolean require_hardware;
};

GType gst_vtdec_get_type (void);
GST_ELEMENT_REGISTER_DECLARE (vtdec);
GST_ELEMENT_REGISTER_DECLARE (vth264dec);
GST_ELEMENT_REGISTER_DECLARE (vth265dec);
GST_ELEMENT_REGISTER_DECLARE (vtav1dec);
GST_ELEMENT_REGISTER_DECLARE (vtmpeg2dec);
GST_ELEMENT_REGISTER_DECLARE (vtjpegdec);
GST_ELEMENT_REGISTER_DECLARE (vtproresdec);
GST_ELEMENT_REGISTER_DECLARE (vtvp9dec);
#if !TARGET_OS_WATCH
GST_ELEMENT_REGISTER_DECLARE (vtdec_hw);
GST_ELEMENT_REGISTER_DECLARE (vth264dec_hw);
GST_ELEMENT_REGISTER_DECLARE (vth265dec_hw);
GST_ELEMENT_REGISTER_DECLARE (vtav1dec_hw);
GST_ELEMENT_REGISTER_DECLARE (vtmpeg2dec_hw);
GST_ELEMENT_REGISTER_DECLARE (vtjpegdec_hw);
GST_ELEMENT_REGISTER_DECLARE (vtproresdec_hw);
GST_ELEMENT_REGISTER_DECLARE (vtvp9dec_hw);
#endif

gboolean gst_vtdec_register_elements (GstPlugin * plugin);

G_END_DECLS

#endif

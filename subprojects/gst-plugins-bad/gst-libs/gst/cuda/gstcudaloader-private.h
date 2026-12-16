/* GStreamer
 * Copyright (C) 2024 Seungha Yang <seungha@centricular.com>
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

#pragma once

#include <gst/gst.h>
#include <gst/cuda/cuda-gst.h>

G_BEGIN_DECLS

gboolean      gst_cuda_virtual_memory_symbol_loaded (void);

gboolean      gst_cuda_stream_ordered_symbol_loaded (void);

gboolean      gst_cuda_external_resource_interop_symbol_loaded (void);

gboolean      gst_cuda_library_symbol_loaded (void);

/* Private CUDA 12.0+ library API wrappers (opaque handles avoid requiring
 * CUDA 12 SDK headers in public cuda-gst.h). */
typedef void * GstCudaLibraryHandle;
typedef void * GstCudaKernelHandle;

CUresult CUDAAPI GstCuLibraryLoadData   (GstCudaLibraryHandle * library,
                                         const void * code,
                                         void * jitOptions,
                                         void ** jitOptionsValues,
                                         unsigned int numJitOptions,
                                         void * libraryOptions,
                                         void ** libraryOptionValues,
                                         unsigned int numLibraryOptions);

CUresult CUDAAPI GstCuLibraryUnload     (GstCudaLibraryHandle library);

CUresult CUDAAPI GstCuLibraryGetKernel  (GstCudaKernelHandle * pKernel,
                                         GstCudaLibraryHandle library,
                                         const char * name);

CUresult CUDAAPI GstCuKernelGetFunction (CUfunction * pFunc,
                                         GstCudaKernelHandle kernel);

G_END_DECLS

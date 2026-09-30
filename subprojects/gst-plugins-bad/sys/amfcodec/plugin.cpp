/* GStreamer
 * Copyright (C) 2022 Seungha Yang <seungha@centricular.com>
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

/**
 * plugin-amfcodec:
 *
 * Since: 1.22
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <vector>
#include <memory>
#include <unordered_map>
#include <gst/gst.h>
#ifdef G_OS_WIN32
#include <gst/d3d11/gstd3d11.h>
#ifdef HAVE_GST_D3D12
#include <gst/d3d12/gstd3d12.h>
#endif
#include <wrl.h>
#include <versionhelpers.h>
#endif //G_OS_WIN32
#ifdef HAVE_GST_VULKAN
#include <gst/vulkan/vulkan.h>
#include "gstvkamfextensions.h"
#include "gstamfvkcommon.h"
#include "include/core/VulkanAMF.h"
#endif
#include <core/Factory.h>
#include "gstamfutils.h"
#include "gstamfh264enc.h"
#include "gstamfh265enc.h"
#include "gstamfav1enc.h"
#include "gstamfhqscaler.h"
#include "gstamfvqenhancer.h"

#include <glib/gi18n-lib.h>
#include <cstring>

/* *INDENT-OFF* */
#ifdef G_OS_WIN32
using namespace Microsoft::WRL;
#endif //G_OS_WIN32
using namespace amf;
/* *INDENT-ON* */

/* Registers all AMF elements for one GPU. */
static gboolean
gst_amf_register_elements (GstPlugin * plugin, GPtrArray * devices,
    AMFContext * context)
{
  if (devices->len == 0)
    return FALSE;

  gst_amf_h264_enc_register (plugin, devices, (gpointer) context,
      GST_RANK_PRIMARY);
  gst_amf_h265_enc_register (plugin, devices, (gpointer) context,
      GST_RANK_PRIMARY);
  gst_amf_av1_enc_register (plugin, devices, (gpointer) context, GST_RANK_NONE);
  gst_amf_hq_scaler_register (plugin, devices, (gpointer) context,
      GST_RANK_NONE);
  gst_amf_vq_enhancer_register (plugin, devices, (gpointer) context,
      GST_RANK_NONE);
  return TRUE;
}

#ifdef HAVE_GST_VULKAN
/* Enables the instance extensions AMF needs. Must run before
 * gst_vulkan_instance_open(); unsupported names are skipped. */
static gboolean
enable_instance_extensions (GstVulkanInstance * instance, GError ** error)
{
  /* Extensions can only be enabled once the supported set is known. */
  if (!gst_vulkan_instance_fill_info (instance, error))
    return FALSE;

#define AMF_VK_ENABLE_INSTANCE(name) \
  if (!gst_vulkan_instance_enable_extension (instance, name)) \
    GST_INFO ("Vulkan instance extension %s not available", name);
  AMF_VK_INSTANCE_EXTENSION_NAMES (AMF_VK_ENABLE_INSTANCE);
#undef AMF_VK_ENABLE_INSTANCE

  return TRUE;
}

/* Enables the device extensions AMF needs. Must run before
 * gst_vulkan_device_open(); unsupported names are skipped. */
static void
enable_device_extensions (GstVulkanDevice * device)
{
#define AMF_VK_ENABLE_DEVICE(name) \
  if (!gst_vulkan_device_enable_extension (device, name)) \
    GST_INFO_OBJECT (device, "Vulkan device extension %s not available", name);
  AMF_VK_DEVICE_EXTENSION_NAMES (AMF_VK_ENABLE_DEVICE);
#undef AMF_VK_ENABLE_DEVICE
}

#ifdef G_OS_WIN32
/* *INDENT-OFF* */
typedef std::unordered_map <gint64, guint32> GstAmfVkLuidIndexMap;
typedef std::vector <bool> GstAmfVkClaimedArray;
/* *INDENT-ON* */

/* Maps each Vulkan physical device LUID, in gst_d3d11_luid_to_int64()
 * form, to its device index. */
static GstAmfVkLuidIndexMap
gst_vulkan_build_luid_index_map (GstVulkanInstance * instance)
{
  GstAmfVkLuidIndexMap luid_to_idx;
  PFN_vkGetPhysicalDeviceProperties2
      get_props2 = (PFN_vkGetPhysicalDeviceProperties2)
      gst_vulkan_instance_get_proc_address (instance,
      "vkGetPhysicalDeviceProperties2");

  if (!get_props2)
    return luid_to_idx;

  for (guint32 i = 0; i < instance->n_physical_devices; i++) {
    VkPhysicalDeviceIDProperties id_props = { };
    VkPhysicalDeviceProperties2 props2 = { };

    id_props.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
    props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
    props2.pNext = &id_props;

    get_props2 (instance->physical_devices[i], &props2);

    if (id_props.deviceLUIDValid) {
      gint64 cur_luid;

      memcpy (&cur_luid, id_props.deviceLUID, VK_LUID_SIZE);
      luid_to_idx[cur_luid] = i;
    }
  }

  return luid_to_idx;
}
#endif /* G_OS_WIN32 */

/* Creates, opens and AMF-initializes the Vulkan device at physical-device
 * index @idx, lazily creating *@context (shared with a D3D context on
 * Windows) if it doesn't exist yet. Returns NULL on any failure. @is_amd_vendor
 * is set as soon as the vendor-ID check passes, independent of whether
 * context creation or AMF init below it succeeds.
 *
 * AMF keeps the pointer passed to InitVulkan() rather than copying the
 * struct, so on success *@amf_device_out must stay alive until after
 * *@context is terminated and released; the caller frees it with g_free().
 * Runtimes older than GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION can't import an
 * external device: AMF then creates its own (InitVulkan (NULL)) and
 * *@amf_device_out stays NULL. */
static GstVulkanDevice *
gst_amf_vk_device_create_and_init (GstPlugin * plugin, AMFFactory * amf_factory,
    AMFContext ** context, GstVulkanInstance * instance, guint idx,
    AMFVulkanDevice ** amf_device_out, bool *is_amd_vendor)
{
  GstVulkanDevice *vulkan_device;
  AMFVulkanDevice *amf_device;
  AMF_RESULT result;
  GError *error = nullptr;

  *amf_device_out = nullptr;

  vulkan_device = gst_vulkan_device_new_with_index (instance, idx);
  if (!vulkan_device) {
    GST_WARNING ("Failed to create Vulkan device for index %u", idx);
    gst_plugin_add_status_warning (plugin,
        N_("Failed to create Vulkan device"));
    return nullptr;
  }

  /* Skip non-AMD devices before opening them. */
  if (vulkan_device->physical_device->properties.vendorID != 0x1002
      && vulkan_device->physical_device->properties.vendorID != 0x1022) {
    gst_clear_object (&vulkan_device);
    return nullptr;
  }

  *is_amd_vendor = true;

  enable_device_extensions (vulkan_device);

  if (!gst_vulkan_device_open (vulkan_device, &error)) {
    GST_WARNING_OBJECT (vulkan_device,
        "Failed to open Vulkan device for index %u: %s", idx,
        error ? error->message : "unknown error");
    gst_plugin_add_status_warning (plugin, N_("Failed to open Vulkan device"));
    g_clear_error (&error);
    gst_clear_object (&vulkan_device);
    return nullptr;
  }

  /* Shared with the D3D side on Windows; create only if not already
   * created for this adapter. */
  if (!context || !*context) {
    result = amf_factory->CreateContext (context);
    if (result != AMF_OK) {
      GST_WARNING_OBJECT (vulkan_device,
          "Failed to create AMF context for device index %u, result %"
          GST_AMF_RESULT_FORMAT, idx, GST_AMF_RESULT_ARGS (result));
      gst_plugin_add_status_warning (plugin,
          N_("Failed to create AMF context"));
      gst_clear_object (&vulkan_device);
      return nullptr;
    }
  }

  if (gst_amf_get_version () >= GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION) {
    amf_device = g_new0 (AMFVulkanDevice, 1);
    amf_device->cbSizeof = sizeof (AMFVulkanDevice);
    amf_device->hInstance = vulkan_device->instance->instance;
    amf_device->hPhysicalDevice = vulkan_device->physical_device->device;
    amf_device->hDevice = vulkan_device->device;
  } else {
    GST_INFO_OBJECT (vulkan_device, "AMF runtime older than "
        GST_AMF_VERSION_FORMAT ", letting AMF create its own Vulkan device",
        GST_AMF_VERSION_ARGS (GST_AMF_VULKAN_ZERO_COPY_MIN_VERSION));
    amf_device = nullptr;
  }

  auto context1 = AMFContext1Ptr (*context);
  if (context1 == nullptr)
    result = AMF_NO_INTERFACE;
  else
    result = context1->InitVulkan (amf_device);
  if (result != AMF_OK) {
    GST_WARNING_OBJECT (vulkan_device,
        "AMF InitVulkan failed for device index %u, result %"
        GST_AMF_RESULT_FORMAT, idx, GST_AMF_RESULT_ARGS (result));
    gst_plugin_add_status_warning (plugin, N_("AMF InitVulkan failed"));
    g_free (amf_device);
    gst_clear_object (&vulkan_device);
    return nullptr;
  }

  *amf_device_out = amf_device;
  return vulkan_device;
}
#endif /* HAVE_GST_VULKAN */

#ifdef G_OS_WIN32
static gboolean
plugin_init_windows (GstPlugin * plugin, AMFFactory * amf_factory)
{
  bool have_amd_gpu = false;
  ComPtr < IDXGIFactory1 > factory;
  HRESULT hr;
#ifdef HAVE_GST_VULKAN
  using GstVulkanInstancePtr =
      std::unique_ptr < GstVulkanInstance, void (*) (gpointer) >;
  GstVulkanInstancePtr instance (nullptr, gst_object_unref);
  GstAmfVkLuidIndexMap vk_luid_to_idx;
  GstAmfVkClaimedArray vk_claimed;
#endif

  if (!IsWindows8OrGreater ()) {
    gst_plugin_add_status_warning (plugin,
        N_("This plugin requires at least Windows 8 or newer."));
    return TRUE;
  }

  hr = CreateDXGIFactory1 (IID_PPV_ARGS (&factory));
  if (FAILED (hr)) {
    /* Shouldn't happen, this means all DirectX bits would not be functional */
    gst_plugin_add_status_error (plugin, N_("Unable to enumerate GPUs."));
    return TRUE;
  }


#ifdef HAVE_GST_VULKAN
  /* Vulkan is optional on Windows, so failures here are only warnings. */
  instance.reset (gst_vulkan_instance_new ());
  if (!instance) {
    gst_plugin_add_status_warning (plugin,
        N_("Unable to create Vulkan instance, Vulkan support disabled."));
  } else {
    GError *error = nullptr;

    if (!enable_instance_extensions (instance.get (), &error)
        || !gst_vulkan_instance_open (instance.get (), &error)) {
      GST_WARNING ("Failed to open Vulkan instance: %s",
          error ? error->message : "unknown error");
      gst_plugin_add_status_warning (plugin,
          N_("Unable to open Vulkan instance, Vulkan support disabled."));
      g_clear_error (&error);
      instance.reset ();
    } else {
      vk_claimed.resize (instance->n_physical_devices, false);
      vk_luid_to_idx = gst_vulkan_build_luid_index_map (instance.get ());
    }
  }
#endif

  /* Pair each AMD DXGI adapter with its Vulkan device by LUID so one
   * AMFContext serves D3D11, D3D12 and Vulkan. */
  for (guint idx = 0;; idx++) {
    ComPtr < IDXGIAdapter1 > adapter;
    AMFContext *context = nullptr;
    DXGI_ADAPTER_DESC desc;
    gint64 luid;
    AMF_RESULT result;
    GstD3D11Device *d3d11_device = nullptr;
#ifdef HAVE_GST_D3D12
    GstD3D12Device *d3d12_device = nullptr;
#endif
#ifdef HAVE_GST_VULKAN
    GstVulkanDevice *vulkan_device = nullptr;
    AMFVulkanDevice *amf_vk_device = nullptr;
    guint vk_idx = G_MAXUINT;
#endif

    hr = factory->EnumAdapters1 (idx, &adapter);
    if (FAILED (hr))
      break;

    hr = adapter->GetDesc (&desc);
    if (FAILED (hr)) {
      GST_WARNING ("Failed to get DXGI adapter desc for index %u", idx);
      gst_plugin_add_status_warning (plugin, N_("Failed to query GPU adapter"));
      continue;
    }

    if (desc.VendorId != 0x1002 && desc.VendorId != 0x1022)
      continue;

    have_amd_gpu = true;
    luid = gst_d3d11_luid_to_int64 (&desc.AdapterLuid);

#ifdef HAVE_GST_VULKAN
    /* Claim the Vulkan device first so the leftover scan below skips it even
     * if init fails. */
    if (instance) {
      auto it = vk_luid_to_idx.find (luid);
      if (it != vk_luid_to_idx.end ()) {
        vk_idx = it->second;
        vk_claimed[vk_idx] = true;
      }
    }
#endif

    result = amf_factory->CreateContext (&context);
    if (result != AMF_OK) {
      GST_WARNING ("Failed to create AMF context for adapter index %u, "
          "result %" GST_AMF_RESULT_FORMAT, idx, GST_AMF_RESULT_ARGS (result));
      gst_plugin_add_status_warning (plugin,
          N_("Failed to create AMF context"));
      continue;
    }

    d3d11_device = gst_d3d11_device_new_for_adapter_luid (luid,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT);
    if (!d3d11_device) {
      GST_WARNING ("Failed to create D3D11 device for adapter index %u", idx);
      gst_plugin_add_status_warning (plugin,
          N_("Failed to create D3D11 device"));
    } else {
      ID3D11Device *d3d11_handle =
          gst_d3d11_device_get_device_handle (d3d11_device);
      D3D_FEATURE_LEVEL feature_level = d3d11_handle->GetFeatureLevel ();
      AMF_DX_VERSION dx_ver = (feature_level >= D3D_FEATURE_LEVEL_11_1) ?
          AMF_DX11_1 : AMF_DX11_0;

      result = context->InitDX11 (d3d11_handle, dx_ver);
      if (result != AMF_OK) {
        GST_WARNING_OBJECT (d3d11_device,
            "AMF InitDX11 failed for adapter index %u, result %"
            GST_AMF_RESULT_FORMAT, idx, GST_AMF_RESULT_ARGS (result));
        gst_clear_object (&d3d11_device);
      }
    }

#ifdef HAVE_GST_D3D12
    /* DX11 support does not imply DX12 support. */
    d3d12_device = gst_d3d12_device_new_for_adapter_luid (luid);
    if (d3d12_device) {
      ID3D12Device *d3d12_handle =
          gst_d3d12_device_get_device_handle (d3d12_device);
      auto context2 = AMFContext2Ptr (context);
      if (context2 == nullptr)
        result = AMF_NO_INTERFACE;
      else
        result = context2->InitDX12 (d3d12_handle, AMF_DX12);
      if (result != AMF_OK) {
        GST_INFO_OBJECT (d3d12_device,
            "AMF InitDX12 failed for adapter index %u, result %"
            GST_AMF_RESULT_FORMAT ", continuing without D3D12", idx,
            GST_AMF_RESULT_ARGS (result));
        gst_clear_object (&d3d12_device);
      }
    } else {
      GST_INFO ("No D3D12 device available for adapter index %u, "
          "continuing without D3D12", idx);
    }
#endif

#ifdef HAVE_GST_VULKAN
    /* Try Vulkan even if D3D failed, the adapter can still register
     * Vulkan-only. */
    if (instance && vk_idx != G_MAXUINT) {
      bool is_amd = false;

      vulkan_device = gst_amf_vk_device_create_and_init (plugin, amf_factory,
          &context, instance.get (), vk_idx, &amf_vk_device, &is_amd);
    }
#endif

    {
      GPtrArray *devices = g_ptr_array_new ();

      if (d3d11_device)
        g_ptr_array_add (devices, GST_OBJECT (d3d11_device));
#ifdef HAVE_GST_D3D12
      if (d3d12_device)
        g_ptr_array_add (devices, GST_OBJECT (d3d12_device));
#endif
#ifdef HAVE_GST_VULKAN
      if (vulkan_device)
        g_ptr_array_add (devices, GST_OBJECT (vulkan_device));
#endif

      if (!gst_amf_register_elements (plugin, devices, context)) {
        gchar *msg =
            g_strdup_printf (N_
            ("No devices successfully created for adapter with LUID %"
                G_GINT64_FORMAT), luid);

        GST_WARNING ("%s", msg);
        gst_plugin_add_status_warning (plugin, msg);
        g_free (msg);
      }
      g_ptr_array_free (devices, TRUE);
    }

    context->Terminate ();
    context->Release ();

    gst_clear_object (&d3d11_device);
#ifdef HAVE_GST_D3D12
    gst_clear_object (&d3d12_device);
#endif
#ifdef HAVE_GST_VULKAN
    g_free (amf_vk_device);
    gst_clear_object (&vulkan_device);
#endif
  }

#ifdef HAVE_GST_VULKAN
  /* Register Vulkan devices that matched no DXGI adapter. */
  if (instance) {
    for (guint idx = 0; idx < instance->n_physical_devices; idx++) {
      AMFContext *context = nullptr;
      AMFVulkanDevice *amf_vk_device = nullptr;
      bool is_amd = false;
      GstVulkanDevice *vulkan;

      if (vk_claimed[idx])
        continue;

      vulkan = gst_amf_vk_device_create_and_init (plugin, amf_factory,
          &context, instance.get (), idx, &amf_vk_device, &is_amd);

      if (is_amd)
        have_amd_gpu = true;

      if (vulkan) {
        GPtrArray *devices = g_ptr_array_new ();

        g_ptr_array_add (devices, GST_OBJECT (vulkan));
        gst_amf_register_elements (plugin, devices, context);
        g_ptr_array_free (devices, TRUE);
      }

      /* The context references the VkDevice, so release it first. */
      if (context) {
        context->Terminate ();
        context->Release ();
      }
      g_free (amf_vk_device);
      gst_clear_object (&vulkan);
    }
  }
#endif

  if (!have_amd_gpu) {
    gst_plugin_add_status_warning (plugin,
        N_("No AMD graphics cards detected!"));
  }

  return TRUE;
}
#else /* !G_OS_WIN32 */
static gboolean
plugin_init_linux (GstPlugin * plugin, AMFFactory * amf_factory)
{
  bool have_amd_gpu = false;
  GError *error = nullptr;
  using GstVulkanInstancePtr =
      std::unique_ptr < GstVulkanInstance, void (*) (gpointer) >;
  GstVulkanInstancePtr instance (gst_vulkan_instance_new (), gst_object_unref);

  if (!instance) {
    gst_plugin_add_status_error (plugin,
        N_("Unable to create Vulkan instance."));
    return TRUE;
  }

  if (!enable_instance_extensions (instance.get (), &error)
      || !gst_vulkan_instance_open (instance.get (), &error)) {
    gst_plugin_add_status_error (plugin, N_("Unable to enumerate GPUs."));
    g_clear_error (&error);
    return TRUE;
  }

  for (guint idx = 0; idx < instance->n_physical_devices; idx++) {
    AMFContext *context = nullptr;
    AMFVulkanDevice *amf_vk_device = nullptr;
    bool is_amd = false;
    GstVulkanDevice *vulkan = gst_amf_vk_device_create_and_init (plugin,
        amf_factory, &context, instance.get (), idx, &amf_vk_device, &is_amd);

    if (is_amd)
      have_amd_gpu = true;

    if (vulkan) {
      GPtrArray *devices = g_ptr_array_new ();

      g_ptr_array_add (devices, GST_OBJECT (vulkan));
      gst_amf_register_elements (plugin, devices, context);
      g_ptr_array_free (devices, TRUE);
    }

    /* The context references the VkDevice, so release it first. */
    if (context) {
      context->Terminate ();
      context->Release ();
    }
    g_free (amf_vk_device);
    gst_clear_object (&vulkan);
  }

  if (!have_amd_gpu) {
    gst_plugin_add_status_warning (plugin,
        N_("No AMD graphics cards detected!"));
  }

  return TRUE;
}
#endif /* G_OS_WIN32 */

static gboolean
plugin_init (GstPlugin * plugin)
{
  AMFFactory *amf_factory;

  if (!gst_amf_init_once ()) {
    gst_plugin_add_status_warning (plugin,
        "AMF runtime library \"" AMF_DLL_NAMEA "\" was not found.");
    return TRUE;
  }

  amf_factory = (AMFFactory *) gst_amf_get_factory ();
  if (!amf_factory) {
    gst_plugin_add_status_warning (plugin, "AMF factory is not valid.");
    return TRUE;
  }
#ifdef G_OS_WIN32
  return plugin_init_windows (plugin, amf_factory);
#else
  return plugin_init_linux (plugin, amf_factory);
#endif
}

GST_PLUGIN_DEFINE (GST_VERSION_MAJOR,
    GST_VERSION_MINOR,
    amfcodec,
    "AMD AMF Codec plugin",
    plugin_init, VERSION, "LGPL", GST_PACKAGE_NAME, GST_PACKAGE_ORIGIN)

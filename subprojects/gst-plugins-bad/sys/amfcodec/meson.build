amf_sources = [
  'gstamfencoder.cpp',
  'gstamfh264enc.cpp',
  'gstamfh265enc.cpp',
  'gstamfav1enc.cpp',
  'gstamfbasefilter.cpp',
  'gstamfd3dcommon.cpp',
  'gstamfhqscaler.cpp',
  'gstamfvqenhancer.cpp',
  'gstamfvkcommon.cpp',
  'gstamfutils.cpp',
  'plugin.cpp',
]

amf_headers = [
  'gstamfutils.h',
  'gstamfencoder.h',
  'gstamfh265enc.h',
  'gstamfh264enc.h',
  'gstamfav1enc.h',
  'gstamfbasefilter.h',
  'gstamfd3dcommon.h',
  'gstamfhqscaler.h',
  'gstamfvqenhancer.h',
  'gstamfvkcommon.h',
]

doc_sources = []
foreach s: amf_sources + amf_headers
  doc_sources += meson.current_source_dir() / s
endforeach

plugin_sources += {
  'amfcodec': pathsep.join(doc_sources)
}

amf_option = get_option('amfcodec')
if amf_option.disabled()
  subdir_done()
endif

if host_system not in ['windows', 'linux']
  if amf_option.enabled()
    error('amfcodec plugin is only supported on Windows and Linux')
  endif
  subdir_done()
endif

platform_deps = []
extra_args = ['-DGST_USE_UNSTABLE_API']
extra_cpp_args = []

# Optional integration with the GStreamer Vulkan helpers: when available we
# advertise to neighbouring elements (via a #GstContext query) the Vulkan
# instance/device extensions AMF expects to be enabled on a shared
# #GstVulkanInstance / #GstVulkanDevice.
# Video extensions are required: AMF needs a video decode queue on the shared
# VkDevice to initialize.
have_gst_vulkan_video = gstvulkan_dep.found() \
    and vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') == 1

if have_gst_vulkan_video
  platform_deps += [gstvulkan_dep]
  extra_args += ['-DHAVE_GST_VULKAN=1']
endif

if host_system == 'windows'
  if not gstd3d11_dep.found()
    if amf_option.enabled()
      error('The amf was enabled explicitly, but required d3d11 was not found')
    else
      subdir_done()
    endif
  endif

  code = '''
  #include <windows.h>
  #if !(WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_APP) && !WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP))
  #error "Not building for UWP"
  #endif'''
  if cc.compiles(code, name : 'building for UWP')
    if amf_option.enabled()
      error('amf plugin does not support UWP')
    else
      subdir_done()
    endif
  endif

  # Encoder needs to do sleep() by API design
  winmm_lib = cc.find_library('winmm', required: amf_option)
  if not winmm_lib.found() or not cc.has_header('mmsystem.h')
    if amf_option.enabled()
      error('Required winmm dependency is not available')
    else
      subdir_done()
    endif
  endif

  platform_deps += [gstd3d11_dep, winmm_lib]

  if gstd3d12_dep.found()
    platform_deps += [gstd3d12_dep]
    extra_args += ['-DHAVE_GST_D3D12=1']
  endif
  if gstvulkan_dep.found() and not have_gst_vulkan_video
    warning('amfcodec: gstreamer-vulkan-1.0 was built without video extensions; ' +
            'disabling the AMF Vulkan on Windows')
  endif

  if have_gst_vulkan_video
    # GStreamer's Vulkan headers only include vulkan_core.h, so define this to
    # get the win32 extensions used in gstvkamfextensions.h.
    extra_args += ['-DVK_USE_PLATFORM_WIN32_KHR']
  endif
else
  if not have_gst_vulkan_video
    if amf_option.enabled()
      error('The amf was enabled explicitly, but required gstreamer-vulkan-1.0 with video extensions was not found')
    else
      subdir_done()
    endif
  endif
endif

if cxx.get_id() != 'msvc'
  extra_cpp_args = cxx.get_supported_arguments([
    # and MinGW 32bits compiler seems to be complaining about redundant-decls
    '-Wno-redundant-decls',
    # Various SDK header issue
    '-Wno-class-memaccess',
    '-Wno-attributes',
    '-Wno-format',
    '-Wno-format-nonliteral',
    '-Wno-format-security',
    # ../sys/amfcodec/include/core/PropertyStorage.h:87:50: error: 'virtual void amf::AMFPropertyStorage::RemoveObserver(amf::AMFPropertyStorageObserver*)' was hidden [-Werror=overloaded-virtual=]
    '-Wno-overloaded-virtual',
    '-Wno-undef'
  ])
endif

gstamfcodec = library('gstamfcodec',
  amf_sources,
  c_args : gst_plugins_bad_args + extra_args,
  cpp_args : gst_plugins_bad_args + extra_args + extra_cpp_args,
  include_directories : [configinc, include_directories('include')],
  dependencies : [gstbase_dep, gstvideo_dep, gstpbutils_dep, gstcodecparsers_dep, gmodule_dep] + platform_deps,
  install : true,
  install_dir : plugins_install_dir,
)

plugins += [gstamfcodec]

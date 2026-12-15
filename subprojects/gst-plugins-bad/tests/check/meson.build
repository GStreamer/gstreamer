valgrind_dep = dependency('valgrind', required: false).partial_dependency(compile_args : true)
if valgrind_dep.found()
  cdata.set('HAVE_VALGRIND', 1)
endif

have_registry = true # FIXME get_option('registry')

libparser = static_library('parser',
  'elements/parser.c',
  install : false,
  dependencies : [gst_dep, gstcheck_dep],
)

libparser_dep = declare_dependency(link_with: libparser,
  sources: ['elements/parser.h'])

# FIXME: automagic
exif_dep = dependency('libexif', version : '>= 0.6.16', required : false)

# Since nalutils API is internal, need to build it again
nalutils_dep = gstcodecparsers_dep.partial_dependency (compile_args: true, includes: true)

enable_gst_play_tests = get_option('gst_play_tests')
libsoup_dep = dependency('libsoup-3.0', include_type: 'system', required: enable_gst_play_tests,
                         default_options: {'tests': false})

# Sources, skip condition, extra dependencies, extra sources, parallel execution
# Tests that autoplug Apple media elements must not contend for those services.
base_tests = [
  [['elements/aesenc.c'], not aes_dep.found(), [aes_dep]],
  [['elements/aesdec.c'], not aes_dep.found(), [aes_dep]],
  [['elements/aiffparse.c'], get_option('aiff').disabled()],
  [['elements/alphacombine.c'], get_option('codecalpha').disabled()],
  [['elements/asfmux.c'], get_option('asfmux').disabled()],
  [['elements/audiovisualizer.c'], get_option('audiovisualizers').disabled()],
  [['elements/autoconvert.c'], get_option('autoconvert').disabled()],
  [['elements/autovideoconvert.c'], get_option('autoconvert').disabled()],
  [['elements/avwait.c'], get_option('timecode').disabled()],
  [['elements/camerabin.c'], get_option('camerabin2').disabled()],
  [['elements/ccconverter.c'], get_option('closedcaption').disabled(), [gstvideo_dep]],
  [['elements/cccombiner.c'], get_option('closedcaption').disabled()],
  [['elements/ccextractor.c'], get_option('closedcaption').disabled()],
  [['elements/cudaconvert.c'], false, [gstgl_dep, gmodule_dep]],
  [['elements/cudafilter.c'], false, [gstgl_dep, gmodule_dep]],
  [['elements/cudaoverlaycompositor.c'], not gstcuda_dep.found(), [gstvideo_dep, gstcuda_dep, gstcuda_stub_dep]],
  [['elements/dashsink.c'], false, [], [], host_system != 'darwin'],
  [['elements/d3d11colorconvert.c'], host_machine.system() != 'windows', ],
  [['elements/d3d11videosink.c'], host_machine.system() != 'windows', ],
  [['elements/fdkaac.c'], not fdkaac_dep.found(), ],
  [['elements/gdpdepay.c'], get_option('gdp').disabled()],
  [['elements/gdppay.c'], get_option('gdp').disabled()],
  [['elements/h263parse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/h264parse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/h264timestamper.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/h265parse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/h265seiinserter.c'], get_option('closedcaption').disabled(), [gstcodecparsers_dep]],
  [['elements/h266parse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/hlsdemux_m3u8.c'], not hls_dep.found(), [hls_dep]],
  [['elements/id3mux.c'], get_option('id3tag').disabled()],
  [['elements/interlace.c'], get_option('interlace').disabled()],
  [['elements/ioutracker.c'], get_option('tensordecoders').disabled(), gstanalytics_dep],
  [['elements/tfliteinference.c', 'elements/inference-utils.c'], get_option('tflite').disabled() or not tensorflow_lite_dep.found() or not tensorflow_lite_header_found],
  [['elements/onnxinference.c', 'elements/inference-utils.c'], get_option('onnx').disabled() or not onnxrt_dep.found()],
  [['elements/jpeg2000parse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/line21.c'], get_option('closedcaption').disabled()],
  [['elements/mfvideosrc.c'], host_machine.system() != 'windows', ],
  [['elements/mpegtsdemux.c'], get_option('mpegtsdemux').disabled(), [gstmpegts_dep]],
  [['elements/mpegtsmux.c'], get_option('mpegtsmux').disabled(), [gstmpegts_dep]],
  [['elements/mpeg4videoparse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/mpegvideoparse.c'], false, [libparser_dep, gstcodecparsers_dep]],
  [['elements/msdkh264enc.c'], not have_msdk, [msdk_dep]],
  [['elements/mxfdemux.c'], get_option('mxf').disabled()],
  [['elements/mxfmux.c'], get_option('mxf').disabled()],
  [['elements/nvenc.c'], false, [gstgl_dep, gmodule_dep]],
  [['elements/nvdec.c'], not gstgl_dep.found(), [gstgl_dep, gmodule_dep]],
  [['elements/svthevcenc.c'], not svthevcenc_dep.found(), [svthevcenc_dep]],
  [['elements/openjpeg.c'], not openjpeg_dep.found(), [openjpeg_dep]],
  [['elements/pcapparse.c'], false, [libparser_dep]],
  [['elements/pnm.c'], get_option('pnm').disabled()],
  [['elements/proxysink.c'], get_option('proxy').disabled()],
  [['elements/qroverlay.c'], not qrencode_dep.found() or not json_dep.found()],
  [['elements/ristrtpext.c']],
  [['elements/ristsink.c'], false, [gio_dep]],
  [['elements/ristsrc.c'], false, [gio_dep]],
  [['elements/rtponvifparse.c'], get_option('onvif').disabled()],
  [['elements/rtponviftimestamp.c'], get_option('onvif').disabled()],
  [['elements/rtpsrc.c'], get_option('rtp').disabled()],
  [['elements/rtpsink.c'], get_option('rtp').disabled()],
  [['elements/sdpdemux.c'], get_option('sdp').disabled(), [gstsdp_dep]],
  [['elements/srt.c'], not srt_dep.found(), [srt_dep]],
  [['elements/srtp.c'], not srtp_dep.found(), [srtp_dep]],
  [['elements/switchbin.c'], get_option('switchbin').disabled()],
  [['elements/videoframe-audiolevel.c'], get_option('videoframe_audiolevel').disabled()],
  [['elements/viewfinderbin.c']],
  [['elements/vkcolorconvert.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['elements/vkdownload.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['elements/vkdeviceprovider.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['elements/vkimageidentity.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['elements/vkupload.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['elements/vkav1dec.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/vkh264dec.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/vkh265dec.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/vkvp9dec.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/vkh264enc.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/vkh265enc.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['elements/voamrwbenc.c'], not voamrwbenc_dep.found(), [voamrwbenc_dep]],
  [['elements/vp9parse.c'], false, [gstcodecparsers_dep]],
  [['pipelines/vp9parse-vpcc.c']],
  [['elements/av1parse.c'], false, [gstcodecparsers_dep]],
  [['elements/wasapi.c'], host_machine.system() != 'windows', ],
  [['elements/wasapi2.c'], host_machine.system() != 'windows', ],
  [['libs/h264parser.c'], false, [gstcodecparsers_dep]],
  [['libs/h264picture.c'], false, [gstcodecs_dep]],
  [['libs/h265parser.c'], false, [gstcodecparsers_dep]],
  [['libs/h266parser.c'], false, [gstcodecparsers_dep]],
  [['libs/insertbin.c'], false, [gstinsertbin_dep]],
  [['libs/isoff.c'], false, [gstisoff_dep]],
  [['libs/nalutils.c', '../../gst-libs/gst/codecparsers/nalutils.c'], false, [nalutils_dep]],
  [['libs/mpegts.c'], false, [gstmpegts_dep]],
  [['libs/mpegvideoparser.c'], false, [gstcodecparsers_dep]],
  [['libs/mse.c'], not gstmse_private_test_dep.found(), [gstmse_private_test_dep]],
  [['libs/planaraudioadapter.c'], false, [gstbadaudio_dep]],
  [['libs/play.c'], not enable_gst_play_tests, [gstplay_dep, libsoup_dep], [], host_system != 'darwin'],
  [['libs/vc1parser.c'], false, [gstcodecparsers_dep]],
  [['libs/vp8parser.c'], false, [gstcodecparsers_dep]],
  [['libs/vp9parser.c'], false, [gstcodecparsers_dep]],
  [['libs/av1parser.c'], false, [gstcodecparsers_dep]],
  [['libs/h264bitwriter.c'], false, [gstcodecparsers_dep]],
  [['libs/h265bitwriter.c'], false, [gstcodecparsers_dep]],
  [['libs/vkformat.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkutils-requested-ext.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/av1bitwriter.c'], false, [gstcodecparsers_dep]],
  [['libs/vp9bitwriter.c'], false, [gstcodecparsers_dep]],
  [['libs/jpegbitwriter.c'], false, [gstcodecparsers_dep]],
  [['libs/vkmemory.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/analyticsmeta.c'], false, [gstanalytics_dep], [ ], true, ['analytics-lib']],
  [['libs/analytics_tensorlistmeta.c'], false, [gstanalytics_dep]],
  [['libs/analytics_modelinfo.c'], false, [gstanalytics_dep]],
  [['libs/analyticsvideoutils.c'], false, [gstanalytics_dep], [ ], true, ['analytics-lib']],
  [['libs/analyticsinferenceutils.c'], false, [gstanalytics_dep], [ ], true, ['analytics-lib']],
  [['libs/vkwindow.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkdevice.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkcommandpool.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkimage.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkinstance.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkimagebufferpool.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkbufferpool.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['libs/vkoperation.c'], not gstvulkan_dep.found(), [gstvulkan_dep]],
  [['libs/vkvideodecode.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep]],
  [['libs/vkvideoencodeh264.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep, gstcodecparsers_dep]],
  [['libs/vkvideoencodeh265.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep, gstcodecparsers_dep]],
  [['libs/vkvideoencodeav1.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstvulkan_dep, gstcodecparsers_dep]],
  [['libs/h26xgopmapper.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstcodecparsers_dep], ['../../ext/vulkan/base/gsth26xgopmapper.c']],
  [['libs/h264encoder.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstcodecparsers_dep, gstvideo_dep, gstpbutils_dep], ['../../ext/vulkan/base/gsth264encoder.c', '../../ext/vulkan/base/gsth26xgopmapper.c']],
  [['libs/h265encoder.c'], not gstvulkan_dep.found() or vulkan_conf.get('GST_VULKAN_HAVE_VIDEO_EXTENSIONS') != 1, [gstcodecparsers_dep, gstvideo_dep, gstpbutils_dep], ['../../ext/vulkan/base/gsth265encoder.c', '../../ext/vulkan/base/gsth26xgopmapper.c']],
  [['libs/d3d11device.cpp'], not gstd3d11_dep.found(), [gstd3d11_dep]],
  [['libs/d3d11memory.c'], not gstd3d11_dep.found(), [gstd3d11_dep]],
  [['libs/cudaconverter.c'], not gstcuda_dep.found(), [gstcuda_dep, gstcuda_stub_dep]],
  [['libs/cudamemory.c'], not gstcuda_dep.found(), [gstcuda_dep, gstcuda_stub_dep]],
  [['libs/d3d12device.cpp'], not gstd3d12_dep.found(), [gstd3d12_dep]],
  [['elements/adaptive_demux_uri.c', 'elements/test_http_src.c'], get_option('hls').disabled()],
]

# Needs the SPIR-V shaders compiled for the vulkan plugin
if gstvulkan_dep.found() and is_variable('vulkan_compiled_shader_sources') and vulkan_compiled_shader_sources.length() > 0
  base_tests += [
    [['libs/vkfullscreenquad.c'], false, [gstvulkan_dep], vulkan_compiled_shader_sources],
  ]
endif

# Make sure our headers are C++ clean
if add_languages('cpp', native: false, required: false)
  base_tests += [
    [['libs/gstlibscpp.cc'], false ],
  ]
endif

# FIXME: unistd dependency, unstable or not tested yet on windows
if host_machine.system() != 'windows'
  base_tests += [
    [['elements/assrender.c'], not ass_dep.found(), [ass_dep]],
    [['elements/avtpaafpay.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpaafdepay.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpcrfbase.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpcrfcheck.c'], not avtp_dep.found(), [avtp_dep], ['../../ext/avtp/gstavtpcrfutil.c']],
    [['elements/avtpcrfsync.c'], not avtp_dep.found(), [avtp_dep], ['../../ext/avtp/gstavtpcrfutil.c', '../../ext/avtp/gstavtpcrfbase.c']],
    [['elements/avtpcrfutil.c'], not avtp_dep.found(), [avtp_dep], ['../../ext/avtp/gstavtpcrfutil.c', '../../ext/avtp/gstavtpcrfbase.c']],
    [['elements/avtpcvfpay.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpcvfdepay.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpsink.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/avtpsrc.c'], not avtp_dep.found(), [avtp_dep]],
    [['elements/clockselect.c'], get_option('debugutils').disabled()],
    [['elements/curlhttpsink.c'], not curl_dep.found(), [curl_dep]],
    [['elements/curlhttpsrc.c'], not curl_dep.found(), [curl_dep, gio_dep]],
    [['elements/curlfilesink.c'],
        not curl_dep.found() or not cdata.has('HAVE_UNISTD_H'), [curl_dep]],
    [['elements/curlftpsink.c'], not curl_dep.found(), [curl_dep]],
    [['elements/curlsmtpsink.c'], not curl_dep.found(), [curl_dep]],
    [['elements/dash_mpd.c'], not xml2_dep.found(), [xml2_dep]],
    [['elements/dtls.c'], not libcrypto_dep.found() or not openssl_dep.found (), [libcrypto_dep]],
    [['elements/faac.c'],
        not faac_dep.found() or not cdata.has('HAVE_UNISTD_H'),
        [faac_dep]],
    [['elements/faad.c'],
        not faad_dep.found() or not have_faad_2_7 or not cdata.has('HAVE_UNISTD_H'),
        [faad_dep]],
    [['elements/jifmux.c'],
        not exif_dep.found() or not cdata.has('HAVE_UNISTD_H'), [exif_dep]],
    [['elements/jpegparse.c'], not cdata.has('HAVE_UNISTD_H')],
    [['elements/netsim.c']],
    [['elements/shm.c'], not shm_enabled, shm_deps],
    [['elements/unixfd.c'], not gio_unix_dep.found()],
    [['elements/vmaf.c'], get_option('vmaf').disabled() or not libvmaf_dep.found(), [libvmaf_dep]],
    [['elements/voaacenc.c'],
        not voaac_dep.found() or not cdata.has('HAVE_UNISTD_H'), [voaac_dep]],
    [['elements/webrtcbin.c'], not libnice_dep.found(), [gstwebrtc_dep]],
    [['elements/x265enc.c'], not x265_dep.found(), [x265_dep, gstcodecparsers_dep]],
    [['elements/zbar.c'], not zbar_dep.found(), [zbar_dep]],
    [['elements/zxing.c'], not zxing_dep.found(), [zxing_dep]],
    [['elements/lc3.c'], not lc3_dep.found(), [lc3_dep]],
  ]
endif

if host_system == 'darwin'
  videotoolbox_dep = dependency('VideoToolbox')
  avfoundation_test_dep = dependency('appleframeworks', modules : ['Foundation', 'AVFoundation'])
  iosurface_test_dep = dependency('IOSurface')
  vtdec_test_deps = []
  if gstgl_dep.found()
    vtdec_test_deps += [declare_dependency(compile_args : ['-DHAVE_GST_GL'])]
  endif
  # Tests using Apple media services run alone to avoid resource contention.
  base_tests += [
    [['elements/avfsources-videometa.c'], false, [avfoundation_test_dep], [], false],
    [['pipelines/avfsources-output-paths.c'], false, [avfoundation_test_dep, iosurface_test_dep, gstallocators_dep], [], false],
    [['elements/vtdec.c'], false, vtdec_test_deps],
    [['pipelines/avfassetsrc-supplemental.c'], false, [videotoolbox_dep], [], false],
    [['pipelines/avfassetsrc-partial.c'], false, [], [], false],
    [['pipelines/vtdec-output-paths.c'], false, [iosurface_test_dep, gstallocators_dep], [], false],
    [['pipelines/vtenc-iosurface-input.c'], false, [dependency('appleframeworks', modules : ['CoreFoundation', 'CoreVideo', 'IOSurface']), gstallocators_dep], [], false],
  ]

  if subsystem == 'macos'
    base_tests += [
      [['generic/avfdeviceprovider.c'], false, [], [], false],
      [['elements/avfdeviceidentity.c'], false, [], [], false]
    ]
  endif
endif

# linux only tests
if host_machine.system() == 'linux'
  base_tests += [
    [['elements/vapostproc.c'], not gstva_dep.found(), [gstva_dep]],
    [['elements/vacompositor.c'], not gstva_dep.found(), [gstva_dep]],
    [['elements/vah265enc.c'], not gstva_dep.found(), [gstva_dep, gstcodecparsers_dep]],
  ]
endif

fsmod = import('fs')
test_defines = [
  '-UG_DISABLE_ASSERT',
  '-UG_DISABLE_CAST_CHECKS',
  '-DGST_CHECK_TEST_ENVIRONMENT_BEACON="GST_STATE_IGNORE_ELEMENTS"',
  '-DGST_TEST_FILES_PATH="' + fsmod.as_posix(meson.current_source_dir()) + '/../files"',
  '-DTEST_PATH="' + fsmod.as_posix(meson.current_build_dir()) + '/media"',
  '-DDASH_MPD_DATADIR=' + fsmod.as_posix(meson.current_source_dir()) + '/elements/dash_mpd_data',
  '-DGST_TFLITE_TEST_DATA_PATH="' + fsmod.as_posix(meson.current_source_dir()) + '/elements/tfliteinference_data"',
  '-DGST_ONNX_TEST_DATA_PATH="' + fsmod.as_posix(meson.current_source_dir()) + '/elements/onnxinference_data"',
  '-DGST_OPENJPEG_TEST_DATA_PATH="' + fsmod.as_posix(meson.current_source_dir()) + '/elements/openjpeg_data"',
  '-DGST_USE_UNSTABLE_API',
]

test_deps = [gst_dep, gstapp_dep, gstbase_dep, gstbadaudio_dep,
             gstbasecamerabin_dep, gstphotography_dep, gstwebrtc_dep,
             gstmpegts_dep, gstplay_dep, gstplayer_dep,
             gstanalytics_dep, gstinsertbin_dep, gst_transcoder_dep,
             gstpbutils_dep, gstcontroller_dep, gstaudio_dep,
             gstvideo_dep, gstrtp_dep, gsturidownloader_dep,
             gstcheck_dep, gio_dep, gsttag_dep]

if get_option('mse').enabled()
  test_defines += '-DGST_HAVE_MSE'
  test_deps += gstmse_dep
endif

pluginsdirs = [  ]

if gst_dep.type_name() == 'pkgconfig'
  pbase = dependency('gstreamer-plugins-base-' + api_version)

  pluginsdirs = [gst_dep.get_variable('pluginsdir'),
                 pbase.get_variable('pluginsdir')]
  gst_plugin_scanner_dir = gst_dep.get_variable('pluginscannerdir')
else
  gst_plugin_scanner_dir = subproject('gstreamer').get_variable('gst_scanner_dir')
endif
gst_plugin_scanner_path = join_paths(gst_plugin_scanner_dir, 'gst-plugin-scanner')

extra_args = cc.get_supported_arguments(['-Wno-aggregate-return'])

# XXX: our MinGW 32bits toolchain complians when ComPtr is in use
if host_system == 'windows' and cc.get_id() != 'msvc'
  mingw_args = cc.get_supported_arguments([
    '-Wno-redundant-decls',
  ])

  extra_args += mingw_args
endif

foreach t : base_tests
  fnames = t.get(0)
  test_name = fnames[0].split('.').get(0).underscorify()
  skip_test = false
  extra_deps = [ ]

  if t.length() >= 3
    extra_deps = t.get(2)
  endif

  if t.length() >= 2
    skip_test = t.get(1)
  endif

  extra_sources = t.get(3, [ ])
  is_parallel = t.get(4, true)
  extra_suites = t.get(5, [''])

  if not skip_test
    exe = executable(test_name, fnames, extra_sources,
      include_directories : [configinc],
      c_args : gst_plugins_bad_args + test_defines + extra_args,
      cpp_args : gst_plugins_bad_args + test_defines + extra_args,
      dependencies : [libm] + test_deps + extra_deps,
    )

    env = environment()
    env.set('GST_PLUGIN_SYSTEM_PATH_1_0', '')
    env.set('CK_DEFAULT_TIMEOUT', '20')
    env.set('GST_STATE_IGNORE_ELEMENTS', '')
    env.set('GST_PLUGIN_PATH_1_0', [meson.global_build_root()] + pluginsdirs)
    env.set('GST_REGISTRY', join_paths(meson.current_build_dir(), '@0@.registry'.format(test_name)))
    env.set('GST_PLUGIN_LOADING_WHITELIST', 'gstreamer', 'gst-plugins-base',
      'gst-plugins-good', 'gst-plugins-ugly','gst-libav', 'libnice',
      'gst-plugins-bad@' + meson.project_build_root())
    env.set('GST_PLUGIN_SCANNER_1_0', gst_plugin_scanner_path)
    test(test_name, exe, env: env, timeout: 3 * 60, is_parallel: is_parallel,
      suite: extra_suites)
  endif
endforeach

# orc tests
orc_tests = [
  ['orc_bayer', files('../../gst/bayer/gstbayerorc.orc')],
  ['orc_fieldanalysis', files('../../gst/fieldanalysis/gstfieldanalysisorc.orc')],
  ['orc_gaudieffects', files('../../gst/gaudieffects/gstgaudieffectsorc.orc')],
  ['orc_scenechange', files('../../gst/videofilters/gstscenechangeorc.orc')],
]

orc_test_dep = dependency('', required : false)
if have_orcc
  # FIXME: there should really just be a separate orc-test-0.4.pc file for this
  if orc_dep.type_name() == 'pkgconfig'
    orc_test_dep = cc.find_library('orc-test-0.4', required : false)
  else
    orc_test_dep = dependency('', fallback: ['orc', 'orc_test_dep'], required: false)
  endif
endif

if have_orcc and orc_test_dep.found()
  foreach t : orc_tests
    tname = t[0]
    torcfile = t[1]
    tcfilename = '@0@.c'.format(tname)
    test_c = custom_target(tcfilename,
      output: tcfilename,
      input: torcfile,
      command: [orcc, '--include', 'stdint.h', '--test', '-o', '@OUTPUT@', '@INPUT@'])
    test_exe = executable(tname, test_c, dependencies: [orc_dep, orc_test_dep])
    test(tname, test_exe)
  endforeach
endif

if enable_gst_play_tests
  subdir ('media')
endif

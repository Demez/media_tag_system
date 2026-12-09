cmake_minimum_required( VERSION 3.18 FATAL_ERROR )

# use folders for visual studio
set_property( GLOBAL PROPERTY USE_FOLDERS ON )

set( CMAKE_CONFIGURATION_TYPES "Debug;Release;RelWithDebInfo" )

set( CMAKE_POSITION_INDEPENDENT_CODE ON )
set( CMAKE_SHARED_LIBRARY_PREFIX "" )

option( MIMALLOC "Use mimalloc" OFF )

project( foto_falcon )

set( PROJ_OBJ "obj" )
set( PROJ_OUT "${CMAKE_CURRENT_LIST_DIR}/out" )
set( THIRDPARTY_DIR "${CMAKE_CURRENT_LIST_DIR}/thirdparty" )

set( CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJ_OUT} )
set( CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJ_OUT} )
set( CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJ_OUT} )

foreach( OUTPUTCONFIG ${CMAKE_CONFIGURATION_TYPES} )
    string( TOUPPER ${OUTPUTCONFIG} OUTPUTCONFIG )
    set( CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${PROJ_OUT} )
    set( CMAKE_LIBRARY_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${PROJ_OUT} )
    set( CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${PROJ_OUT} )
endforeach( OUTPUTCONFIG ${CMAKE_CONFIGURATION_TYPES} )

# set( CMAKE_SHARED_LIBRARY_PREFIX "" )

set_property( GLOBAL PROPERTY PREFIX "" )
set_property( GLOBAL PROPERTY USE_FOLDERS ON )

set( CMAKE_CXX_STANDARD 23 )
set( CMAKE_EXPORT_COMPILE_COMMANDS ON )

set( APP_ICO )

# Compiler/Platform specifc options
if ( MSVC )
	add_compile_definitions(
		_AMD64_ __x86_64 __amd64
		NOMINMAX
		_CRT_SECURE_NO_WARNINGS
		
		# TODO: ideally i only want this in debug, but i may still need it in release
		# https://stackoverflow.com/questions/28702665/warning-lnk4098-defaultlib-libcmt-conflicts-with-use-of-other-libs-use-node
		# _ALLOW_RUNTIME_LIBRARY_MISMATCH _ALLOW_ITERATOR_DEBUG_LEVEL_MISMATCH _ALLOW_MSC_VER_MISMATCH
		
		_UNICODE=1
		UNICODE=1
	)
	
	# Use these runtime libraries for both so it doesn't crash smh my head
	# actually this is useless right now because of core.dll, god dammit
	# set_property( GLOBAL PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" )
	
	# set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" )
	# set_property( GLOBAL PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL" )

	# set( MSVC_VERSION 1939 )

	add_compile_options(
		"/WX"               # treat warnings as errors
		# "/Wall"             # Show ALL Warnings
		"/W4"               # Warning Level 4
		"/MP"               # multi-threaded compilation
		"/permissive-"      # make MSVC very compliant
		"/Zc:__cplusplus"   # set the __cplusplus macro to be the correct version
		# "/fp:fast"          # fast floating point model
		"/GF"               # string pooling: allows compiler to create a single copy of identical strings in the program image and in memory during execution
		
		# disable stupid warnings
		"/wd4100"  # 'X' unreferenced formal paramter
		"/wd4189"  # local variable is initialized but not referenced
		"/wd4996"  # The POSIX name for this item is deprecated.

		# there's a lot of number type conversions, don't feel like dealing with that currently
		"/wd4244"  # conversion from 'X' to 'Y', possible loss of data
		"/wd4267"  # conversion from 'X' to 'Y', possible loss of data (yes there's 2 idk why)

		# this one can be brought back later, but it's annoying when overhauling stuff
		"/wd4505"  # unreferenced function with internal linkage has been removed
		
	#	"/wd4305"  # truncation from 'double' to 'float'
	#	"/wd4464"  # relative include path contains ".."
	#	"/wd4668"  # 'X' is not defined as a preprocessor macro, replacing '0' for '#if/#elif' (floods with win32 stuff)
	#	"/wd4514"  # 'X' unreferenced inline function has been removed
	#	"/wd4505"  # 'X' unreferenced function with internal linkage has been removed
	#	"/wd4201"  # nonstandard extension used: nameless struct/union (used in glm)
	#	"/wd5045"  # Compiler will insert Spectre mitigation for memory load if /Qspectre switch specified
    #
	#	"/wd4706"  # assignment within conditional expression
	#	
	#	# probably temporary
	#	"/wd4365"  # signed/unsigned mismatch
	#	"/wd4061"  # enumerator 'X' in switch of enum 'Y' is not explicitly handled by a case label
	#	
	#	# padding stuff
	#	"/wd4324"  # 'X' structure was padded due to alignment specifier
	#	"/wd4820"  # 'X' bytes padding added after data member 'Y'
    #
	#	# Treat these warnings as errors
    #
	#	# MSVC doesn't care about this one, but this errors on gcc and can help catch a mistake i made unknowingly
	#	"/we4002"  # Too many arguments for function-like macro invocation
	
		# I accidently get this a lot with printing std::string, so I want this to error so I know i made a mistake
		"/we4840"  # non-portable use of class 'type' as an argument to a variadic function
		
	#	# This is self-explanitory
	#	"/we4129"  # 'X' unrecognized character escape sequence
	)

	set( COMPILE_OPTIONS_DEBUG
		"/Od"        # no optimizations
		"/ZI"        # edit and continue
		"/fp:except" # raise floating point exceptions
		# "/fsanitize=address" # use address sanitizing in Debug (incompatible with /INCREMENTAL and /ZI)
	)
	
	set( COMPILE_OPTIONS_RELEASE
		"/fp:fast"
	)
	
	add_compile_options(
		"$<$<CONFIG:Debug>:${COMPILE_OPTIONS_DEBUG}>"
		"$<$<CONFIG:Release>:${COMPILE_OPTIONS_RELEASE}>"
		"$<$<CONFIG:RelWithDebInfo>:${COMPILE_OPTIONS_RELEASE}>"
	)
	
	set( LINK_OPTIONS_DEBUG
		"/INCREMENTAL"
		"/NODEFAULTLIB:libcmt"
	)
	
	set( LINK_OPTIONS_RELEASE
		""
	)
	
	add_link_options(
		"$<$<CONFIG:Debug>:${LINK_OPTIONS_DEBUG}>"
		"$<$<CONFIG:Release>:${LINK_OPTIONS_RELEASE}>"
		"$<$<CONFIG:RelWithDebInfo>:${LINK_OPTIONS_RELEASE}>"
	)
	
	add_link_options(
		"/SUBSYSTEM:WINDOWS"
		# "/INCREMENTAL"
	)

	link_libraries( Dwmapi ntdll )

	# App Icon
	set( APP_ICO assets/foto_falcon_icon.rc )
	
	# TODO: move all these copying of files to the thirdparty.py script, and have a check to make sure it was run before cmake was run
	# do a version compare, store a version number here and in thirdparty, if out of sync, fail until they build it
	# or build it in here?
	message( "Copying SDL3" )
	configure_file( "thirdparty/SDL3/lib/x64/SDL3.dll" "${PROJ_OUT}/SDL3.dll" COPYONLY )
	
	message( "Copying MPV" )
	configure_file( "thirdparty/mpv/libmpv-2.dll" "${PROJ_OUT}/libmpv-2.dll" COPYONLY )
	
	message( "Copying SPNG" )
	configure_file( "thirdparty/libspng/build/Release/spng.dll" "${PROJ_OUT}/spng.dll" COPYONLY )
	
	message( "Copying turbojpeg" )
	configure_file( "thirdparty/libjpeg-turbo/build/Release/turbojpeg.dll" "${PROJ_OUT}/turbojpeg.dll" COPYONLY )
	
	message( "Copying FreeImage" )
	configure_file( "thirdparty/FreeImageRe/bin/FreeImage.dll" "${PROJ_OUT}/FreeImage.dll" COPYONLY )
	configure_file( "thirdparty/FreeImageRe/bin/heif.dll" "${PROJ_OUT}/heif.dll" COPYONLY )
	
	message( "Copying kdl" )
	configure_file( "thirdparty/ckdl/build/Release/kdl.dll" "${PROJ_OUT}/kdl.dll" COPYONLY )
	
	message( "Copying jxl" )
	configure_file( "thirdparty/libjxl/build/lib/Release/jxl.dll" "${PROJ_OUT}/jxl.dll" COPYONLY )
	configure_file( "thirdparty/libjxl/build/lib/Release/jxl_cms.dll" "${PROJ_OUT}/jxl_cms.dll" COPYONLY )
	configure_file( "thirdparty/libjxl/build/lib/Release/jxl_threads.dll" "${PROJ_OUT}/jxl_threads.dll" COPYONLY )
	
	configure_file( "thirdparty/libjxl/build/third_party/brotli/Release/brotlicommon.dll" "${PROJ_OUT}/brotlicommon.dll" COPYONLY )
	configure_file( "thirdparty/libjxl/build/third_party/brotli/Release/brotlidec.dll" "${PROJ_OUT}/brotlidec.dll" COPYONLY )
	configure_file( "thirdparty/libjxl/build/third_party/brotli/Release/brotlienc.dll" "${PROJ_OUT}/brotlienc.dll" COPYONLY )

	message( "Copying ffmpeg libraries" )
	configure_file( "thirdparty/ffmpeg/bin/avcodec-63.dll" "${PROJ_OUT}/avcodec-63.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/avdevice-63.dll" "${PROJ_OUT}/avdevice-63.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/avfilter-12.dll" "${PROJ_OUT}/avfilter-12.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/avformat-63.dll" "${PROJ_OUT}/avformat-63.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/avutil-61.dll" "${PROJ_OUT}/avutil-61.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/swresample-7.dll" "${PROJ_OUT}/swresample-7.dll" COPYONLY )
	configure_file( "thirdparty/ffmpeg/bin/swscale-10.dll" "${PROJ_OUT}/swscale-10.dll" COPYONLY )

	#message( "Copying mimalloc" )
	#configure_file( "thirdparty/mimalloc/out/msvc-x64/Release/mimalloc-redirect.dll" "${PROJ_OUT}/mimalloc-redirect.dll" COPYONLY )
	#configure_file( "thirdparty/mimalloc/out/msvc-x64/Release/mimalloc.dll" "${PROJ_OUT}/mimalloc.dll" COPYONLY )
	
else()  # linux
	link_libraries( GL )
	
	add_compile_definitions(
		_FILE_OFFSET_BITS=64
		_TIME_BITS=64
	)

	message( "Copying SPNG" )
	configure_file( "thirdparty/libspng/build/libspng.so" "${PROJ_OUT}/libspng.so" COPYONLY )

	message( "Copying turbojpeg" )
	configure_file( "thirdparty/libjpeg-turbo/build/libturbojpeg.so" "${PROJ_OUT}/libturbojpeg.dll" COPYONLY )

	message( "Copying FreeImage" )
	configure_file( "thirdparty/FreeImageRe/lib/libFreeImage.so" "${PROJ_OUT}/libFreeImage.so" COPYONLY )
	configure_file( "thirdparty/FreeImageRe/lib/libheif.so" "${PROJ_OUT}/libheif.so" COPYONLY )

	message( "Copying kdl" )
	configure_file( "thirdparty/ckdl/build/libkdl.so" "${PROJ_OUT}/libkdl.so" COPYONLY )

	message( "Copying jxl" )
	configure_file( "thirdparty/libjxl/build/lib/libjxl.so" "${PROJ_OUT}/libjxl.so" COPYONLY )
	configure_file( "thirdparty/libjxl/build/lib/libjxl_cms.so" "${PROJ_OUT}/libjxl_cms.so" COPYONLY )
	configure_file( "thirdparty/libjxl/build/lib/libjxl_threads.so" "${PROJ_OUT}/libjxl_threads.so" COPYONLY )

	configure_file( "thirdparty/libjxl/build/third_party/brotli/libbrotlicommon.so" "${PROJ_OUT}/libbrotlicommon.so" COPYONLY )
	configure_file( "thirdparty/libjxl/build/third_party/brotli/libbrotlidec.so" "${PROJ_OUT}/libbrotlidec.so" COPYONLY )
	configure_file( "thirdparty/libjxl/build/third_party/brotli/libbrotlienc.so" "${PROJ_OUT}/libbrotlienc.so" COPYONLY )
endif()


# ========================================================================================================
# Launchers

if (WIN32)
	include_directories(
		"src/"
		"thirdparty/SDL3/include"
	)

	if( LINUX )
		include_directories( "/usr/include/SDL3" )
	endif()

	link_libraries(	SDL3 )

	if ( WIN32 )
		link_directories( "thirdparty/SDL3/lib/x64"	)
	endif()

	add_executable( foto_falcon_launcher src/launcher.cpp ${APP_ICO} )

	set_target_properties(
		foto_falcon_launcher PROPERTIES
		RUNTIME_OUTPUT_NAME "foto_falcon"
		PDB_NAME "foto_falcon"
	)

	add_executable( foto_falcon_con src/launcher.cpp ${APP_ICO} )

	target_link_options(
		foto_falcon_con PRIVATE
		"/SUBSYSTEM:CONSOLE"
		"/ENTRY:wmainCRTStartup"
	)

	target_link_options(
		foto_falcon_launcher PRIVATE
		"/ENTRY:wmainCRTStartup"
	)

	target_compile_definitions(
		foto_falcon_con PRIVATE
		"CONSOLE_APP"
	)

	set_target_properties(
		foto_falcon_con PROPERTIES
		SUFFIX ".com"
		RUNTIME_OUTPUT_NAME "foto_falcon"
		PDB_NAME "foto_falcon_con"
	)
endif()


# ========================================================================================================

set(
    SRC_FILES
    src/main.cpp
    src/main.h
	src/core.h
    src/thumbnail_loader.cpp
    src/thumbnail_jxl.cpp
    src/thumbnail_libav.cpp
    src/mpv_interface.cpp
    src/mpv_interface.h
    src/image_loader.cpp
	src/media_load.cpp
	src/media_render.cpp
	src/media_scale.cpp
	src/media_zoom.cpp
    src/image.h
    src/memory.cpp
    src/config.cpp
    src/config_options.h
    src/folder_scan.cpp
    src/job_system.cpp
    src/job_system.h
    src/gl_main.cpp
    src/gl_render.cpp
    src/gl_image.cpp

	src/input.cpp
	src/input.h
	src/input_pc.cpp
	src/input_gamepad.cpp
    
	src/ui_main.cpp
	src/ui_main.h
	src/ui_directory_tree.cpp
	src/ui_settings_menu.cpp
    src/ui_view_gallery.cpp
    src/ui_view_gallery_sidebar.cpp
    src/ui_view_gallery_content.cpp
    src/ui_view_media.cpp
	
    src/util.h
    src/util.cpp
    src/util_filesystem.cpp

    src/args.cpp
    src/args.h
    src/handles.h

    src/codecs/loader_jpeg.cpp
    src/codecs/loader_png.cpp
    src/codecs/loader_gif.cpp
    src/codecs/loader_freeimage.cpp
    src/codecs/loader_jpegxl.cpp
    src/codecs/loader_webp.cpp

    src/system/system.h

    src/imgui/imconfig.h
    src/imgui/imgui.cpp
    src/imgui/imgui_demo.cpp
    src/imgui/imgui_draw.cpp
    src/imgui/imgui_impl_opengl3.cpp
    src/imgui/imgui_impl_sdl3.cpp
    src/imgui/imgui_tables.cpp
    src/imgui/imgui_widgets.cpp

    src/imgui/imgui_demez.cpp

	src/glad/glad.c
	src/glad/glad.h
	src/glad/khrplatform.h
)


if ( MSVC )
	set(
		SYSTEM_FILES
		# src/system/win32/foto_falcon.manifest
		src/system/win32/sys_win32.h
		src/system/win32/sys_win32.cpp
		src/system/win32/sys_win32_filesystem.cpp
		src/system/win32/sys_win32_internal.cpp
		src/system/win32/sys_win32_dragdrop.cpp
		src/system/win32/sys_win32_folder_monitor.cpp
	)
else()
	set(
		SYSTEM_FILES
		src/system/linux/sys_linux.cpp
	)
endif()

set( FREETYPE_DIR "thirdparty/freetype" )

set(
	FREETYPE_IMGUI_SRC
	src/imgui/imgui_freetype.cpp
	src/imgui/imgui_freetype.h
)

include_directories( "${FREETYPE_DIR}/include" )
add_compile_definitions( IMGUI_ENABLE_FREETYPE=1 )

file(
	GLOB_RECURSE THIRDPARTY_FILES CONFIGURE_DEPENDS
	thirdparty/*.h
	thirdparty/*.hpp
)

include_directories(
	"src/"
	"src/imgui"
	"src/glad"
	"thirdparty"
	"thirdparty/nativefiledialog/src/include"
	"thirdparty/SDL3/include"
	"thirdparty/libjpeg-turbo/build"
	"thirdparty/libjpeg-turbo/src"
	"thirdparty/libspng/spng"
	"thirdparty/libwebp/src"
	"thirdparty/libwebp/build"
	"thirdparty/mpv/include"
	"thirdparty/FreeImageRe/include"
	"thirdparty/stb"
	"thirdparty/ckdl/include"
	"thirdparty/libjxl/lib/include"
	"thirdparty/libjxl/build/lib/include"
	"thirdparty/ffmpeg/include"

	# wtf
	"thirdparty/sourcepp/include"
	"thirdparty/sourcepp/build/_deps/bufferstream-src/include"
	"thirdparty/sourcepp/ext/half/include"
)

if( LINUX )
	include_directories(
		"/usr/include/SDL3"
	)
endif()

if ( MIMALLOC )
	add_compile_definitions( USE_MIMALLOC=1 )
	include_directories( "thirdparty/mimalloc/include" )
else()
	add_compile_definitions( USE_MIMALLOC=0 )
endif()

link_libraries(
	freetype
	# nfd
	SDL3
	kdl
	spng
	jxl
	jxl_cms
	jxl_threads

	# ffmpeg libs (MSVC links generated delay-load libs below)
	$<$<NOT:$<BOOL:${MSVC}>>:avcodec>
	$<$<NOT:$<BOOL:${MSVC}>>:avformat>
	$<$<NOT:$<BOOL:${MSVC}>>:avutil>
	$<$<NOT:$<BOOL:${MSVC}>>:swscale>

	# why is this library so fat
	sourcepp
	sourcepp_vtfpp
	sourcepp_compression
	miniz
	CMP_Compressonator
	CMP_Core
	CMP_Core_AVX
	CMP_Core_AVX512
	CMP_Core_SSE
	lzma
	zstd_static

	# must be below other libraries, or the compiler will link the other libraries functions to freeimage instead
	FreeImage
)

if ( MIMALLOC )
	link_libraries( mimalloc )
	link_directories( "thirdparty/mimalloc/out/msvc-x64/Release" )
endif()

set( LINK_DIR_DEBUG
	# "${THIRDPARTY_DIR}/nativefiledialog/build/src/Debug"
	"${THIRDPARTY_DIR}/libjpeg-turbo/build/Debug"
	"${THIRDPARTY_DIR}/ckdl/build/Debug"
)

set( LINK_DIR_RELEASE
	# "${THIRDPARTY_DIR}/nativefiledialog/build/src/Release"
	"${THIRDPARTY_DIR}/libjpeg-turbo/build/Release"
	"${THIRDPARTY_DIR}/ckdl/build/Release"
)

set( LINK_DIR_RELEASE_DEBUG_INFO
	# "${THIRDPARTY_DIR}/nativefiledialog/build/src/RelWithDebInfo"
	"${THIRDPARTY_DIR}/libjpeg-turbo/build/Release"
	"${THIRDPARTY_DIR}/ckdl/build/Release"
)

link_directories(
	"thirdparty/mozjpeg/build"
	"thirdparty/libspng/build"
	"thirdparty/libwebp/build"
	"thirdparty/FreeImageRe/lib"

	"thirdparty/sourcepp/build"
	"thirdparty/sourcepp/build/_deps/miniz-build"
	"thirdparty/sourcepp/build/_deps/cmp_compressonator-build/cmp_compressonatorlib"
	"thirdparty/sourcepp/build/_deps/cmp_compressonator-build/cmp_core"
	"thirdparty/sourcepp/build/_deps/liblzma-build"
	"thirdparty/sourcepp/build/_deps/zstd-build/lib"
	
	# i don't want to use static, but for some reason, it can't find the lib when using the dll version?
	"${FREETYPE_DIR}/objs/x64/Release Static"
	
	"$<$<CONFIG:Debug>:${LINK_DIR_DEBUG}>"
	"$<$<CONFIG:Release>:${LINK_DIR_RELEASE}>"
	"$<$<CONFIG:RelWithDebInfo>:${LINK_DIR_RELEASE_DEBUG_INFO}>"
	
	# "thirdparty/nativefiledialog/build/src/${CMAKE_CFG_INTDIR}"
)

if ( WIN32 )
	link_directories(
		"thirdparty/libspng/build/Release"
		"thirdparty/libjxl/build/lib/Release"
		"thirdparty/SDL3/lib/x64"
		"thirdparty/ffmpeg/lib"
	)
	link_libraries(
		turbojpeg
		libwebpdecoder
		libwebpdemux
	)

	set( SRC_FILES ${SRC_FILES} "src/codecs/loader_vtf.cpp" )
elseif( LINUX )
	link_directories(
		"${THIRDPARTY_DIR}/ckdl/build"
		"thirdparty/libjxl/build/lib"
		"thirdparty/libjpeg-turbo/build"
	)
	link_libraries(
		turbojpeg
		stdc++exp
		webpdecoder
		webpdemux
	)
endif()

foreach( OUTPUT_CONFIG ${CMAKE_CONFIGURATION_TYPES} )
	link_directories(
	#	"${FREETYPE_DIR}/objs/x64/${OUTPUT_CONFIG} Static"
	#	"thirdparty/nativefiledialog/build/src/${OUTPUT_CONFIG}"
	#	"thirdparty/libjpeg-turbo/build/${OUTPUT_CONFIG}"
		# "thirdparty/libspng/build/${OUTPUT_CONFIG}"
	)
endforeach( OUTPUT_CONFIG ${CMAKE_CONFIGURATION_TYPES} )

set( ALL_FILES ${SRC_FILES} ${SYSTEM_FILES} ${FREETYPE_IMGUI_SRC} ${THIRDPARTY_FILES} )

if (WIN32)
	add_library( foto_falcon SHARED ${ALL_FILES} )
else()
	add_executable( foto_falcon ${ALL_FILES} )
endif()

if ( MSVC )
	# prebuilt ffmpeg .lib files are MinGW archives, so MSVC /DELAYLOAD ignores them
	# rebuild them from the .def files so ffmpeg actually delay-loads
	set( FFMPEG_DELAY_LIB_DIR "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg_delay_libs" )
	file( MAKE_DIRECTORY "${FFMPEG_DELAY_LIB_DIR}" )
	set( FFMPEG_DELAY_LIBS )
	foreach( FFMPEG_MOD avcodec-63 avformat-63 avutil-61 swscale-10 )
		set( _def "${CMAKE_CURRENT_LIST_DIR}/thirdparty/ffmpeg/lib/${FFMPEG_MOD}.def" )
		set( _lib "${FFMPEG_DELAY_LIB_DIR}/${FFMPEG_MOD}.lib" )
		add_custom_command(
			OUTPUT "${_lib}"
			COMMAND "${CMAKE_LINKER}" /lib /nologo /machine:x64 "/def:${_def}" "/name:${FFMPEG_MOD}.dll" "/out:${_lib}"
			DEPENDS "${_def}"
			COMMENT "Generating MSVC delay-load import library for ${FFMPEG_MOD}.dll"
		)
		list( APPEND FFMPEG_DELAY_LIBS "${_lib}" )
	endforeach()
	add_custom_target( ffmpeg_delay_libs DEPENDS ${FFMPEG_DELAY_LIBS} )
	add_dependencies( foto_falcon ffmpeg_delay_libs )

	target_link_libraries( foto_falcon PRIVATE ${FFMPEG_DELAY_LIBS} delayimp )
	target_link_options( foto_falcon PRIVATE
		"/DELAYLOAD:avcodec-63.dll"
		"/DELAYLOAD:avformat-63.dll"
		"/DELAYLOAD:avutil-61.dll"
		"/DELAYLOAD:swscale-10.dll"
		"/DELAYLOAD:jxl.dll"
		"/DELAYLOAD:jxl_threads.dll"
	)
elseif ( LINUX )
	# skip unused shared libs and resolve symbols lazily on first call
	target_link_options( foto_falcon PRIVATE
		"-Wl,--as-needed"
		"-Wl,-z,lazy"
	)
endif()

set_target_properties(
	foto_falcon PROPERTIES
	PREFIX ""
)

source_group(
	TREE ${CMAKE_CURRENT_LIST_DIR}/src
	PREFIX "Source Files"
	FILES ${SRC_FILES} ${SYSTEM_FILES} ${FREETYPE_IMGUI_SRC}
)

source_group(
	TREE ${CMAKE_CURRENT_LIST_DIR}/thirdparty
	PREFIX "Thirdparty Files"
	FILES ${THIRDPARTY_FILES}
)


#include "main.h"

#include <mutex>

// FFMpeg libraries need to linked as extern C, otherwise you get a bunch of linker errors as a result
// I think there was some other library i got the same error with, hmm
extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/mem.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
#include <libavutil/imgutils.h>
}


#define INBUF_SIZE 4096

static std::mutex          g_libav_mutex;
static std::atomic< bool > g_libav_loaded      = false;
static std::atomic< bool > g_libav_load_failed = false;

static SDL_SharedObject*   g_avutil_module     = nullptr;
static SDL_SharedObject*   g_avcodec_module    = nullptr;
static SDL_SharedObject*   g_avformat_module   = nullptr;
static SDL_SharedObject*   g_swscale_module    = nullptr;

#define LIBAV_FUNC( func ) static decltype( &func ) p_##func = nullptr

// avutil
LIBAV_FUNC( av_log );
LIBAV_FUNC( av_strerror );
LIBAV_FUNC( av_frame_alloc );
LIBAV_FUNC( av_frame_unref );
LIBAV_FUNC( av_frame_get_buffer );
LIBAV_FUNC( av_frame_free );

// avcodec
LIBAV_FUNC( avcodec_alloc_context3 );
LIBAV_FUNC( avcodec_parameters_to_context );
LIBAV_FUNC( avcodec_open2 );
LIBAV_FUNC( avcodec_send_packet );
LIBAV_FUNC( avcodec_receive_frame );
LIBAV_FUNC( avcodec_flush_buffers );
LIBAV_FUNC( avcodec_free_context );
LIBAV_FUNC( av_packet_alloc );
LIBAV_FUNC( av_packet_unref );
LIBAV_FUNC( av_packet_free );

// avformat
LIBAV_FUNC( avformat_open_input );
LIBAV_FUNC( avformat_find_stream_info );
LIBAV_FUNC( av_find_best_stream );
LIBAV_FUNC( av_seek_frame );
LIBAV_FUNC( av_read_frame );
LIBAV_FUNC( avformat_close_input );

// swscale
LIBAV_FUNC( sws_getContext );
LIBAV_FUNC( sws_scale );
LIBAV_FUNC( sws_freeContext );

#define LOAD_LIBAV_FUNC( mod, func )                                                            \
	p_##func = reinterpret_cast< decltype( p_##func ) >( SDL_LoadFunction( mod, #func ) );      \
	if ( p_##func == nullptr )                                                                  \
	{                                                                                           \
		printf( "FFMPEG: Failed to load %s: %s\n", #func, SDL_GetError() );                     \
		return false;                                                                           \
	}


static SDL_SharedObject* load_libav_module( const char* primary, const char* fallback = nullptr )
{
	SDL_SharedObject* mod = SDL_LoadObject( primary );
	if ( !mod && fallback )
		mod = SDL_LoadObject( fallback );

	if ( !mod )
		printf( "FFMPEG: Failed to load %s: %s\n", primary, SDL_GetError() );

	return mod;
}


static void libav_unload_locked()
{
	if ( g_swscale_module )
		SDL_UnloadObject( g_swscale_module );
	if ( g_avformat_module )
		SDL_UnloadObject( g_avformat_module );
	if ( g_avcodec_module )
		SDL_UnloadObject( g_avcodec_module );
	if ( g_avutil_module )
		SDL_UnloadObject( g_avutil_module );

	g_swscale_module  = nullptr;
	g_avformat_module = nullptr;
	g_avcodec_module  = nullptr;
	g_avutil_module   = nullptr;
	g_libav_loaded    = false;
}


static bool libav_load_locked()
{
#if _WIN32
	g_avutil_module   = load_libav_module( "avutil-" AV_STRINGIFY( LIBAVUTIL_VERSION_MAJOR ) ".dll" );
	g_avcodec_module  = load_libav_module( "avcodec-" AV_STRINGIFY( LIBAVCODEC_VERSION_MAJOR ) ".dll" );
	g_avformat_module = load_libav_module( "avformat-" AV_STRINGIFY( LIBAVFORMAT_VERSION_MAJOR ) ".dll" );
	g_swscale_module  = load_libav_module( "swscale-" AV_STRINGIFY( LIBSWSCALE_VERSION_MAJOR ) ".dll" );
#else
	g_avutil_module   = load_libav_module( "libavutil.so." AV_STRINGIFY( LIBAVUTIL_VERSION_MAJOR ), "libavutil.so" );
	g_avcodec_module  = load_libav_module( "libavcodec.so." AV_STRINGIFY( LIBAVCODEC_VERSION_MAJOR ), "libavcodec.so" );
	g_avformat_module = load_libav_module( "libavformat.so." AV_STRINGIFY( LIBAVFORMAT_VERSION_MAJOR ), "libavformat.so" );
	g_swscale_module  = load_libav_module( "libswscale.so." AV_STRINGIFY( LIBSWSCALE_VERSION_MAJOR ), "libswscale.so" );
#endif

	if ( !g_avutil_module || !g_avcodec_module || !g_avformat_module || !g_swscale_module )
		return false;

	LOAD_LIBAV_FUNC( g_avutil_module, av_log );
	LOAD_LIBAV_FUNC( g_avutil_module, av_strerror );
	LOAD_LIBAV_FUNC( g_avutil_module, av_frame_alloc );
	LOAD_LIBAV_FUNC( g_avutil_module, av_frame_unref );
	LOAD_LIBAV_FUNC( g_avutil_module, av_frame_get_buffer );
	LOAD_LIBAV_FUNC( g_avutil_module, av_frame_free );

	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_alloc_context3 );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_parameters_to_context );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_open2 );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_send_packet );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_receive_frame );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_flush_buffers );
	LOAD_LIBAV_FUNC( g_avcodec_module, avcodec_free_context );
	LOAD_LIBAV_FUNC( g_avcodec_module, av_packet_alloc );
	LOAD_LIBAV_FUNC( g_avcodec_module, av_packet_unref );
	LOAD_LIBAV_FUNC( g_avcodec_module, av_packet_free );

	LOAD_LIBAV_FUNC( g_avformat_module, avformat_open_input );
	LOAD_LIBAV_FUNC( g_avformat_module, avformat_find_stream_info );
	LOAD_LIBAV_FUNC( g_avformat_module, av_find_best_stream );
	LOAD_LIBAV_FUNC( g_avformat_module, av_seek_frame );
	LOAD_LIBAV_FUNC( g_avformat_module, av_read_frame );
	LOAD_LIBAV_FUNC( g_avformat_module, avformat_close_input );

	LOAD_LIBAV_FUNC( g_swscale_module, sws_getContext );
	LOAD_LIBAV_FUNC( g_swscale_module, sws_scale );
	LOAD_LIBAV_FUNC( g_swscale_module, sws_freeContext );

	return true;
}


static bool libav_ensure_loaded()
{
	if ( g_libav_loaded )
		return true;

	if ( g_libav_load_failed )
		return false;

	std::lock_guard< std::mutex > lock( g_libav_mutex );

	if ( g_libav_loaded )
		return true;

	if ( g_libav_load_failed )
		return false;

	if ( !libav_load_locked() )
	{
		libav_unload_locked();
		g_libav_load_failed = true;
		return false;
	}

	g_libav_loaded = true;
	return true;
}


static char* libav_error_string( char* errbuf, size_t errbuf_size, int errnum )
{
	p_av_strerror( errnum, errbuf, errbuf_size );
	return errbuf;
}


struct libav_data_t
{
	AVFormatContext* fmt_ctx;
	AVCodecContext*  dec_ctx;
	// AVFilterContext* buffersink_ctx;
	// AVFilterContext* buffersrc_ctx;
	// AVFilterGraph*   filter_graph;
	int              video_stream_index = -1;
	// int64_t          last_pts           = AV_NOPTS_VALUE;

	AVPixelFormat    dst_format;
};


constexpr AVPixelFormat get_dst_av_format( AVPixelFormat src_format )
{
	switch ( src_format )
	{
		default:
			// return AV_PIX_FMT_RGB24;
			return AV_PIX_FMT_BGR24;
			// return AV_PIX_FMT_BGRA;

		case AV_PIX_FMT_YA16BE:
		case AV_PIX_FMT_YA16LE:
		case AV_PIX_FMT_YUVA422P12BE:
		case AV_PIX_FMT_YUVA422P12LE:
		case AV_PIX_FMT_YUVA444P12BE:
		case AV_PIX_FMT_YUVA444P12LE:
		case AV_PIX_FMT_YAF32BE:
		case AV_PIX_FMT_YAF32LE:
		case AV_PIX_FMT_YAF16BE:
		case AV_PIX_FMT_YAF16LE:
			return AV_PIX_FMT_BGRA;
	}
}


constexpr GLenum get_dst_gl_format( AVPixelFormat src_format )
{
	switch ( src_format )
	{
		default:
			printf( "UNHANDLED AVPixelFormat TO GL FORMAT CONVERSION!\n" );
			return GL_RGB;

		case AV_PIX_FMT_BGR24:
			return GL_BGR;

		case AV_PIX_FMT_RGB24:
			return GL_RGB;

		case AV_PIX_FMT_BGRA:
			return GL_BGRA;

		case AV_PIX_FMT_RGBA:
			return GL_RGBA;
	}
}

constexpr int get_dst_channels( GLenum src_format )
{
	switch ( src_format )
	{
		default:
		case GL_BGR:
		case GL_RGB:
			return 3;

		case GL_BGRA:
		case GL_RGBA:
			return 4;
	}
}


bool thumbnail_libav_init()
{
	return true;
}


void thumbnail_libav_shutdown()
{
	std::lock_guard< std::mutex > lock( g_libav_mutex );
	libav_unload_locked();
}

#if 1

enum e_open_file
{
	e_open_file_fail,
	e_open_file_success,
	e_open_file_audio_only,
};


static e_open_file open_input_file( libav_data_t& avdata, const fs::path_char* filename )
{
	const AVCodec* dec{};
	int            ret = 0;

	std::string    filename_utf8{};
	sys_path_to_string( filename, filename_utf8 );

	if ( ( ret = p_avformat_open_input( &avdata.fmt_ctx, filename_utf8.c_str(), NULL, NULL ) ) < 0 )
	{
		p_av_log( NULL, AV_LOG_ERROR, "Cannot open input file\n" );
		return e_open_file_fail;
	}

	if ( ( ret = p_avformat_find_stream_info( avdata.fmt_ctx, NULL ) ) < 0 )
	{
		p_av_log( NULL, AV_LOG_ERROR, "Cannot find stream information\n" );
		return e_open_file_fail;
	}

	//const AVDictionaryEntry* tag = NULL;
	//while ( ( tag = av_dict_iterate( avdata.fmt_ctx->metadata, tag ) ) )
	//	printf( "%s=%s\n", tag->key, tag->value );

	/* dump input information to stderr */
	//av_dump_format( avdata.fmt_ctx, 0, filename_utf8.c_str(), 0 );

	/* select the video stream */
	ret = p_av_find_best_stream( avdata.fmt_ctx, AVMEDIA_TYPE_VIDEO, -1, -1, &dec, 0 );
	if ( ret < 0 )
	{
		p_av_log( NULL, AV_LOG_ERROR, "Cannot find a video stream in the input file\n" );

		// do we have an audio stream?
		ret = p_av_find_best_stream( avdata.fmt_ctx, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0 );
		if ( ret >= 0 )
		{
			// this video container has an audio track at least
			return e_open_file_audio_only;
		}

		return e_open_file_fail;
	}

	avdata.video_stream_index = ret;

	/* create decoding context */
	avdata.dec_ctx            = p_avcodec_alloc_context3( dec );
	if ( !avdata.dec_ctx )
	{
		printf( "FFMPEG: Failed to allocate decoding context\n" );
		return e_open_file_fail;
	}

	p_avcodec_parameters_to_context( avdata.dec_ctx, avdata.fmt_ctx->streams[ avdata.video_stream_index ]->codecpar );

	/* init the video decoder */
	if ( ( ret = p_avcodec_open2( avdata.dec_ctx, dec, NULL ) ) < 0 )
	{
		printf( "FFMPEG: Failed to open decoder\n" );
		p_av_log( NULL, AV_LOG_ERROR, "Cannot open video decoder\n" );
		return e_open_file_fail;
	}

	return e_open_file_success;
}


static const AVCodec* find_media_type( libav_data_t& avdata, AVMediaType type )
{
	/* select the video stream */
	const AVCodec* dec{};
	int            ret = p_av_find_best_stream( avdata.fmt_ctx, type, -1, -1, &dec, 0 );

	if ( ret < 0 )
	{
		// av_log( NULL, AV_LOG_ERROR, "Cannot find a valid stream in the input file\n" );
		return nullptr;
	}

	return dec;
}


static bool write_image_data( libav_data_t& avdata, AVFrame* av_frame, image_t* image )
{
	AVPixelFormat dst_fmt    = get_dst_av_format( avdata.dec_ctx->pix_fmt );

	int           new_width  = avdata.dec_ctx->width;
	int           new_height = avdata.dec_ctx->height;

	util_downscale_resolution( avdata.dec_ctx->width, avdata.dec_ctx->height, app::config.thumbnail_size, new_width, new_height );

	// https://stackoverflow.com/questions/71422496/how-to-save-avframe-as-image-in-c-using-ffmpeg
	// create SWS context for converting from decode pixel format (like YUV420) to BGRA
	struct SwsContext* sws_ctx = NULL;
	sws_ctx                    = p_sws_getContext( avdata.dec_ctx->width,
	                                               avdata.dec_ctx->height,
	                                               avdata.dec_ctx->pix_fmt,
	                                               new_width,
	                                               new_height,
	                                               dst_fmt,
	                                               SWS_BICUBIC,
	                                               NULL,
	                                               NULL,
	                                               NULL );

	AVFrame* dst_frame         = p_av_frame_alloc();

	if ( !dst_frame )
	{
		p_sws_freeContext( sws_ctx );
		p_av_frame_unref( av_frame );

		printf( "FFMPEG: Failed to allocate converted frame!\n" );
		return false;
	}

	dst_frame->format = dst_fmt;
	dst_frame->width  = new_width;
	dst_frame->height = new_height;

	image->width      = dst_frame->width;
	image->height     = dst_frame->height;

	int sts           = p_av_frame_get_buffer( dst_frame, 0 );

	if ( sts < 0 )
	{
		p_sws_freeContext( sws_ctx );
		p_av_frame_free( &dst_frame );
		p_av_frame_unref( av_frame );

		printf( "FFMPEG: Failed to get frame status!\n" );
		return false;
	}

	// convert from input format (e.g YUV420) to BGRX
	sts = p_sws_scale( sws_ctx,
	                   av_frame->data,
	                   av_frame->linesize,
	                   0,
	                   av_frame->height,
	                   dst_frame->data,
	                   dst_frame->linesize );

	if ( sts < 0 )
	{
		p_sws_freeContext( sws_ctx );
		p_av_frame_free( &dst_frame );
		p_av_frame_unref( av_frame );

		printf( "FFMPEG: Failed to convert frame format!\n" );
		return false;
	}

	image->format   = get_dst_gl_format( dst_fmt );
	image->channels = get_dst_channels( image->format );

	image->frame.resize( 1 );
	image_frame_t& frame = image->frame[ 0 ];

	frame.width          = dst_frame->width;
	frame.height         = dst_frame->height;

	// frame.size           = image->width * image->height * image->channels;
	frame.size           = dst_frame->linesize[ 0 ] * frame.height;
	frame.data           = ch_calloc< u8 >( frame.size, e_mem_category_image_data );
	frame.pitch          = dst_frame->linesize[ 0 ];

	for ( size_t i = 0; i < dst_frame->height; i++ )
	{
		memcpy( frame.data + i * dst_frame->linesize[ 0 ], dst_frame->data[ 0 ] + i * dst_frame->linesize[ 0 ], dst_frame->linesize[ 0 ] );
	}

	p_sws_freeContext( sws_ctx );
	p_av_frame_free( &dst_frame );

	return true;
}


static int decode_packet( libav_data_t& avdata, AVFrame* av_frame, const AVPacket* av_packet )
{
	int ret = 0;

	// submit the packet to the decoder
	ret     = p_avcodec_send_packet( avdata.dec_ctx, av_packet );
	if ( ret < 0 )
	{
		if ( ret == AVERROR_EOF )
			return AVERROR_EOF;

		char averr_str[ AV_ERROR_MAX_STRING_SIZE ];
		fprintf( stderr, "Error submitting a packet for decoding (%s)\n", libav_error_string( averr_str, AV_ERROR_MAX_STRING_SIZE, ret ) );
		return -1;
	}

	// get all the available frames from the decoder
	while ( ret >= 0 )
	{
		ret = p_avcodec_receive_frame( avdata.dec_ctx, av_frame );
		if ( ret < 0 )
		{
			// those two return values are special and mean there is no output
			// frame available, but there were no errors during decoding
			if ( ret == AVERROR_EOF )
				return AVERROR_EOF;

			if ( ret == AVERROR( EAGAIN ) )
				return 0;

			char averr_str[ AV_ERROR_MAX_STRING_SIZE ];
			fprintf( stderr, "Error during decoding (%s)\n",  libav_error_string( averr_str, AV_ERROR_MAX_STRING_SIZE, ret ) );
			return -1;
		}

		// av_frame_unref( av_frame );

		return 1;
	}

	return -1;
}


#endif


// seek to closest keyframe to perecentage of file
static bool seek_to_percentage( libav_data_t& avdata, double ratio, int64_t& out_ts )
{
	AVStream* video_stream = avdata.fmt_ctx->streams[ avdata.video_stream_index ];

	int64_t   duration     = avdata.fmt_ctx->duration;
	int64_t   start_time   = avdata.fmt_ctx->start_time;
	int       stream_idx   = -1;

	if ( avdata.fmt_ctx->duration <= 0 )
	{
		// no duration found
		if ( video_stream->duration <= 0 )
			return false;

		// fallback to video duration
		duration   = video_stream->duration;
		start_time = video_stream->start_time;
		stream_idx = avdata.video_stream_index;
	}

	int64_t start = ( start_time != AV_NOPTS_VALUE ) ? start_time : 0;
	out_ts        = start + static_cast< int64_t >( duration * ratio );

	// backwards flag allows to seek the nearest keyframe behind the timestamp we want
	// then we can properly decode forward to the frame we want
	// if ( av_seek_frame( avdata.fmt_ctx, stream_idx, seek_ts, AVSEEK_FLAG_ANY ) < 0 )
	if ( p_av_seek_frame( avdata.fmt_ctx, stream_idx, out_ts, AVSEEK_FLAG_BACKWARD ) < 0 )
		return false;

	// clears old frames out
	p_avcodec_flush_buffers( avdata.dec_ctx );
	return true;
}


int64_t frame_get_timestamp( const AVFrame* frame )
{
	if ( frame->best_effort_timestamp != AV_NOPTS_VALUE )
		return frame->best_effort_timestamp;

	return frame->pts;
}


bool thumbnail_loader_get_video_thumbnail_from_disk( thumbnail_t* thumbnail, int thread_id )
{
	if ( !libav_ensure_loaded() )
		return false;

	libav_data_t avdata{};

	e_open_file  ret = open_input_file( avdata, thumbnail->path );

	if ( ret == e_open_file_audio_only )
		thumbnail->loaded_type = e_media_type_audio;

	if ( ret != e_open_file_success )
	{
		if ( avdata.dec_ctx )
			p_avcodec_free_context( &avdata.dec_ctx );

		if ( avdata.fmt_ctx )
			p_avformat_close_input( &avdata.fmt_ctx );

		return false;
	}

	int64_t seek_ts = 0;
	if ( !seek_to_percentage( avdata, 0.3, seek_ts ) )
	{
		printf( "Failed to seek file\n" );
	}

	AVFrame*     av_frame  = p_av_frame_alloc();
	AVPacket*    av_packet = p_av_packet_alloc();

	if ( !av_frame || !av_packet )
	{
		p_avcodec_free_context( &avdata.dec_ctx );
		p_avformat_close_input( &avdata.fmt_ctx );

		printf( "FFMPEG: Failed to allocate frame or packet!\n" );
		return false;
	}

	image_t*     image = image_create();
	thumbnail->image   = image;

	int  decode_ret    = 0;
	bool hit_eof       = false;
	bool wrote_image   = false;

	while ( p_av_read_frame( avdata.fmt_ctx, av_packet ) <= 0 )
	{
		if ( av_packet->stream_index != avdata.video_stream_index )
		{
			p_av_packet_unref( av_packet );
			continue;
		}

		decode_ret = decode_packet( avdata, av_frame, av_packet );

		if ( decode_ret == -1 )
			break;

		if ( decode_ret == AVERROR_EOF )
		{
			hit_eof = true;
			// printf( "END OF VIDEO STREAM - SEEKING TO START\n" );

			// go to start of file instead
			if ( !seek_to_percentage( avdata, 0.0, seek_ts ) )
				break;
		}

		if ( decode_ret == 1 )
		{
			// check the timestamp, make sure we are at the correct position
			int64_t frame_ts = frame_get_timestamp( av_frame );
			if ( frame_ts < seek_ts && !hit_eof )
			{
				p_av_frame_unref( av_frame );
				continue;
			}

			// TODO: do blank frame detection here

			wrote_image = write_image_data( avdata, av_frame, image );
			p_av_frame_unref( av_frame );
			break;
		}
	}

	p_av_frame_free( &av_frame );
	p_av_packet_free( &av_packet );
	p_avcodec_free_context( &avdata.dec_ctx );
	p_avformat_close_input( &avdata.fmt_ctx );

	return wrote_image;
}


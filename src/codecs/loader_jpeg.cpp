#include "main.h"
#include "util.h"

#include <turbojpeg.h>


struct CodecJPEG: public IImageLoader
{
	tjhandle tjpg = nullptr;

	CodecJPEG()
	{
		image_register_codec( this, false );
	}

	~CodecJPEG()
	{
		if ( tjpg )
			tjDestroy( tjpg );
	}

	void get_supported_formats( std::vector< image_format_info_t >& formats ) override
	{
		formats.reserve( formats.size() + 5 );
		formats.emplace_back( "JPEG", ".jpg" );
		formats.emplace_back( "JPEG", ".jpeg" );
		formats.emplace_back( "JPEG", ".jpe" );
		formats.emplace_back( "JPEG", ".jif" );
		formats.emplace_back( "JPEG", ".jfif" );
	}

	bool check_header( const fs::path& path ) override
	{
		return true;
	}

	bool image_load( const fs::path& path, image_load_info_t& load_info, char* data, size_t data_len ) override
	{
		tjhandle local_tjpg = nullptr;

		if ( load_info.threaded_load )
		{
			local_tjpg = tjInitDecompress();

			if ( local_tjpg == nullptr )
			{
				fprintf( stderr, "CODEC_JPEG: Failed to allocate memory for jpeg decompressor.\n" );
				return false;
			}
		}
		else
		{
			if ( !tjpg )
			{
				tjpg = tjInitDecompress();
				if ( !tjpg )
				{
					fprintf( stderr, "CODEC_JPEG: Failed to allocate memory for jpeg decompressor.\n" );
					return false;
				}
			}

			local_tjpg = tjpg;
		}

		image_t* image = load_info.image;

		int subSamp, colorSpaceInt;

		int ret = tjDecompressHeader3(
		  local_tjpg,
		  (const unsigned char*)data,
		  (unsigned long)data_len,
		  &image->width,
		  &image->height,
		  &subSamp,
		  &colorSpaceInt );

		if ( ret != 0 )
		{
			fprintf( stderr, "CODEC_JPEG: Failed to decompress header on image: %s\n%s\n", tjGetErrorStr2( local_tjpg ), path.string().c_str() );
			if ( load_info.threaded_load )
				tjDestroy( local_tjpg );

			return false;
		}

		int              pixelFmt   = TJPF_BGR;

		TJCS             colorSpace = (TJCS)colorSpaceInt;

		int              scaling_factor_count;
		tjscalingfactor* scaling_factor = tjGetScalingFactors( &scaling_factor_count );

		// best fit
		int              best_width = image->width, best_height = image->height;

		bool             scale_down = ( load_info.target_size.x > 0 && load_info.target_size.y > 0 ) && ( image->width > load_info.target_size.x || image->height > load_info.target_size.y );
		bool             found      = false;

		if ( scale_down )
		{
			for ( int i = 0; i < scaling_factor_count; i++ )
			{
				int scaled_width  = TJSCALED( image->width, scaling_factor[ i ] );
				int scaled_height = TJSCALED( image->height, scaling_factor[ i ] );

				if ( scaled_width > image->width || scaled_height > image->height )
					continue;

				// if ( scaled_width <= best_width && scaled_height <= best_height )
				if ( scaled_width >= load_info.target_size.x && scaled_height >= load_info.target_size.y )
				{
					if ( !found || ( scaled_width < best_width && scaled_height < best_height ) )
					{
						best_width  = scaled_width;
						best_height = scaled_height;
						found       = true;
					}
				}
			}

			// printf( "CODEC_JPEG: SCALED %d x %d -> %d x %d\n", image->width, image->height, best_width, best_height );
		}
		else
		{
			best_width  = image->width;
			best_height = image->height;
		}

		if ( best_width == 0 )
			best_width = image->width;

		if ( best_height == 0 )
			best_height = image->height;

		// one frame
		// image->frame      = ch_realloc( image->frame, 1, e_mem_category_image_data );
		image->frame.clear();
		image->frame.resize( 1 );
		// image->frame[ 0 ] = ch_realloc( image->frame[ 0 ], best_width * best_height * tjPixelSize[ pixelFmt ], e_mem_category_image_data );
		image->frame[ 0 ].data = ch_calloc< u8 >( best_width * best_height * tjPixelSize[ pixelFmt ], e_mem_category_image_data );

		load_info.image->frame[ 0 ].size   = best_width * best_height * tjPixelSize[ pixelFmt ];
		load_info.image->frame[ 0 ].width  = best_width;
		load_info.image->frame[ 0 ].height = best_height;

		if ( !image->frame[ 0 ].data )
		{
			fprintf( stderr, "CODEC_JPEG: Failed to decompress image: %s\n%s\n", tjGetErrorStr2( local_tjpg ), path.string().c_str() );
			if ( load_info.threaded_load )
				tjDestroy( local_tjpg );
			return false;
		}

		int pitch = best_width * tjPixelSize[ pixelFmt ];

		ret       = tjDecompress2(
          local_tjpg,
          (const unsigned char*)data,
          (unsigned long)data_len,
          (unsigned char*)image->frame[ 0 ].data,
          0,
          pitch,
          best_height,
          pixelFmt,
          load_info.load_quick ? TJFLAG_FASTUPSAMPLE | TJFLAG_FASTDCT : TJFLAG_ACCURATEDCT
		);

		if ( ret != 0 )
		{
			fprintf( stderr, "CODEC_JPEG: Failed to decompress image: %s\n%s\n", tjGetErrorStr2( local_tjpg ), path.string().c_str() );
			if ( load_info.threaded_load )
				tjDestroy( local_tjpg );
			ch_free( e_mem_category_image_data, image->frame[ 0 ].data );
			return false;
		}

		if ( load_info.threaded_load )
			tjDestroy( local_tjpg );

		if ( !image->frame[ 0 ].data )
		{
			printf( "CODEC_JPEG: Decompress returned a nullptr?\n" );
			ch_free( e_mem_category_image_data, image->frame[ 0 ].data );
			return false;
		}

		//image->bytes_per_pixel = tjPixelSize[ pixelFmt ];
		image->width        = best_width;
		image->height       = best_height;
		image->format       = GL_BGR;
		image->channels     = 3;
		image->image_format = image_get_format_index_from_ext( ".jpg" );

		return true;
	}
};


// slower than FreeImage for some reason?
static CodecJPEG gCodecJPEG;


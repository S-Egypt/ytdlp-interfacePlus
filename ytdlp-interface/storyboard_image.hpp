#pragma once

// JPEG decode/encode for storyboard sprite sheets and tile thumbnails, using libjpeg-turbo
// (already a project dependency). Memory source/destination API only: no file I/O here.

#include <algorithm>
#include <csetjmp>
#include <cstdlib>
#include <cstdint>
#include <cstdio>
#include <vector>

#include <jpeglib.h>

namespace storyboard_image
{
	struct rgb_image
	{
		unsigned width {0}, height {0};
		std::vector<std::uint8_t> pixels; // RGB, row-major, 3 bytes per pixel
	};

	namespace detail
	{
		struct jpeg_error
		{
			jpeg_error_mgr pub;
			std::jmp_buf jump;
		};

		inline void on_error(j_common_ptr cinfo)
		{
			auto *err {reinterpret_cast<jpeg_error *>(cinfo->err)};
			std::longjmp(err->jump, 1);
		}
	}

	inline bool decode_jpeg(const std::vector<std::uint8_t> &data, rgb_image &out)
	{
		if(data.empty()) return false;
		jpeg_decompress_struct cinfo {};
		detail::jpeg_error jerr {};
		cinfo.err = jpeg_std_error(&jerr.pub);
		jerr.pub.error_exit = detail::on_error;
		if(setjmp(jerr.jump))
		{
			jpeg_destroy_decompress(&cinfo);
			return false;
		}
		jpeg_create_decompress(&cinfo);
		jpeg_mem_src(&cinfo, data.data(), static_cast<unsigned long>(data.size()));
		jpeg_read_header(&cinfo, TRUE);
		cinfo.out_color_space = JCS_RGB;
		jpeg_start_decompress(&cinfo);
		out.width = cinfo.output_width;
		out.height = cinfo.output_height;
		out.pixels.assign(static_cast<size_t>(out.width) * out.height * 3, 0);
		while(cinfo.output_scanline < cinfo.output_height)
		{
			JSAMPROW row {out.pixels.data() + static_cast<size_t>(cinfo.output_scanline) * out.width * 3};
			jpeg_read_scanlines(&cinfo, &row, 1);
		}
		jpeg_finish_decompress(&cinfo);
		jpeg_destroy_decompress(&cinfo);
		return true;
	}

	// Copies a rectangle out of `src`. Returns false if the rectangle is outside the image.
	inline bool crop(const rgb_image &src, unsigned x, unsigned y, unsigned w, unsigned h, rgb_image &out)
	{
		if(w == 0 || h == 0 || x + w > src.width || y + h > src.height) return false;
		out.width = w;
		out.height = h;
		out.pixels.resize(static_cast<size_t>(w) * h * 3);
		for(unsigned row {0}; row < h; ++row)
		{
			const auto *from {src.pixels.data() + ((static_cast<size_t>(y) + row) * src.width + x) * 3};
			std::copy(from, from + static_cast<size_t>(w) * 3, out.pixels.data() + static_cast<size_t>(row) * w * 3);
		}
		return true;
	}

	inline bool encode_jpeg(const rgb_image &img, int quality, std::vector<std::uint8_t> &out)
	{
		if(img.width == 0 || img.height == 0 || img.pixels.size() != static_cast<size_t>(img.width) * img.height * 3) return false;
		jpeg_compress_struct cinfo {};
		detail::jpeg_error jerr {};
		cinfo.err = jpeg_std_error(&jerr.pub);
		jerr.pub.error_exit = detail::on_error;
		unsigned char *buf {nullptr};
		unsigned long buf_size {0};
		if(setjmp(jerr.jump))
		{
			jpeg_destroy_compress(&cinfo);
			std::free(buf);
			return false;
		}
		jpeg_create_compress(&cinfo);
		jpeg_mem_dest(&cinfo, &buf, &buf_size);
		cinfo.image_width = img.width;
		cinfo.image_height = img.height;
		cinfo.input_components = 3;
		cinfo.in_color_space = JCS_RGB;
		jpeg_set_defaults(&cinfo);
		jpeg_set_quality(&cinfo, quality, TRUE);
		jpeg_start_compress(&cinfo, TRUE);
		while(cinfo.next_scanline < cinfo.image_height)
		{
			JSAMPROW row {const_cast<std::uint8_t *>(img.pixels.data()) + static_cast<size_t>(cinfo.next_scanline) * img.width * 3};
			jpeg_write_scanlines(&cinfo, &row, 1);
		}
		jpeg_finish_compress(&cinfo);
		out.assign(buf, buf + buf_size);
		std::free(buf);
		jpeg_destroy_compress(&cinfo);
		return true;
	}
}

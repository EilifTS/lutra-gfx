#pragma once
#include <vector>
#include "CommonStructs.h"

namespace lgx
{
	/* An image with four floats per pixel, for light that can be much brighter than what a screen shows. The colors are
	   linear, and fit a texture with the format RGBA32Float. */
	class HdrImage
	{
	public:
		HdrImage() = default;
		HdrImage(u32 width, u32 height) : width(width), height(height), data(size_t(4) * width * height) {}

		/* Loads a Radiance file, which usually ends with .hdr. Returns false, and leaves the image as it was, if the file could
		   not be read or decoded. Only use it for files that you trust. */
		[[nodiscard]] bool Load(const char* filename);

		/* The same, for the content of a file that is already in memory */
		[[nodiscard]] bool LoadFromMemory(const void* file_content, size_t size);

		u32 Width() const { return width; }
		u32 Height() const { return height; }
		const float* GetDataPtr() const { return data.data(); }
		float GetData(u32 i) const { return data[i]; }
		void SetData(u32 i, float v) { data[i] = v; }

	private:
		u32 width{};
		u32 height{};
		std::vector<float> data{};
	};
}

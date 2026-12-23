#pragma once
#include <vector>
#include "CommonStructs.h"

namespace lgx
{
	class Image
	{
	public:
		Image() {};
		Image(u32 width, u32 height) : width(width), height(height), data(4 * width * height) {}

		/* Loads a PNG or JPG and converts it to RGBA8. Returns false, and leaves the image as it was, if the file could
		   not be read or decoded. Only use it for files that you trust. */
		[[nodiscard]] bool Load(const char* filename);

		/* The same, for the content of a file that is already in memory */
		[[nodiscard]] bool LoadFromMemory(const void* file_content, size_t size);

		/* Writes the image as an RGBA8 PNG. Returns false if it could not be encoded or the file could not be written. */
		bool Save(const char* filename) const;

		u32 Width() const { return width; }
		u32 Height() const { return height; }
		const char* GetDataPtr() const { return data.data(); }
		char GetData(u32 i) const { return data[i]; }
		void SetData(u32 i, const char v) { data[i] = v; }

	private:
		u32 width{};
		u32 height{};
		std::vector<char> data{};
	};
}
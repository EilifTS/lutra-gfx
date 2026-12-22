#pragma once
#include <lutra-gfx/GraphicsContext.h>
#include <lutra-gfx/GraphicsPipeline.h>
#include <lutra-gfx/FrameManager.h>
#include <lutra-gfx/Texture.h>
#include <lutra-gfx/Buffer.h>
#include <lutra-gfx/DepthStencilBuffer.h>

#include <vector>

namespace lgx
{
	struct Sprite
	{
		float x{};
		float y{};
		float w{};
		float h{};

		float src_x{};
		float src_y{};
		float src_w{ 1.0f };
		float src_h{ 1.0f };

		float depth{};
		u32 color{};
		Texture* texture = nullptr;
	};

	class SpriteBatch
	{
	public:
		SpriteBatch(GraphicsContext& ctx);

		SpriteBatch(const SpriteBatch&) = delete;
		SpriteBatch(SpriteBatch&&) = default;
		SpriteBatch& operator=(const SpriteBatch&) = delete;
		SpriteBatch& operator=(SpriteBatch&&) = default;

		void Begin()
		{
			sprite_list.clear();
		}
		void End(FrameManager& frame_manager);
		void Draw(const Sprite& sprite)
		{
			SpriteInternal new_sprite{
				.x = sprite.x,
				.y = sprite.y,
				.w = sprite.w,
				.h = sprite.h,
				.src_x = sprite.src_x,
				.src_y = sprite.src_y,
				.src_w = sprite.src_w,
				.src_h = sprite.src_h,
				.depth = sprite.depth,
				.color = sprite.color,
			};

			if (sprite.texture != nullptr)
			{
				new_sprite.texture_id = sprite.texture->Index();
			}
			sprite_list.push_back(new_sprite);
		}

	private:
		GraphicsContext* ctx{};
		GraphicsPipeline pipeline{};
		DepthStencilBuffer ds_buffer{};

		struct SpriteInternal
		{
			float x{};
			float y{};
			float w{};
			float h{};

			float src_x{};
			float src_y{};
			float src_w{};
			float src_h{};

			float depth{};
			u32 color{};
			u32 texture_id{ 0xFFFFFFFF };
			u32 padding{};
		};

		struct ShaderConstants
		{
			float screen_width{};
			float screen_height{};
			u32 sprite_buffer{};
		};

		std::vector<SpriteInternal> sprite_list{};
		Buffer sprite_buffer{};
	};
}
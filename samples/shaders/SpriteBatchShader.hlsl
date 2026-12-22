#include <lutra-gfx/Bindless.hlsli>

struct SpriteInfo
{
    float2 position;
    float2 size;
    float4 src_rect;
    float depth;
    uint color;
    uint texture_id;
    uint padding;
};

LGX_STORAGE_BUFFERS StructuredBuffer<SpriteInfo> sprite_buffers[];

struct Constants
{
    float2 screen_size;
    uint sprite_buffer;
};

[[vk::push_constant]]
Constants constants;

struct VSInput
{
    uint vertex_id : SV_VertexID;
    uint instance_id : SV_InstanceID;
};

struct VSVarying
{
    float4 position : SV_Position;
    float2 uv : TexCoord0;
    float4 color : TexCoord1;
    uint texture_id : TexCoord2;
};

struct PSOutput
{
    float4 color : SV_Target0;
};

VSVarying VS(VSInput input)
{
    VSVarying output;
    
    const SpriteInfo sprite_info = sprite_buffers[constants.sprite_buffer][input.instance_id];
    const float2 sprite_position = 2.0f * (sprite_info.position - 0.5 * constants.screen_size) / constants.screen_size;
    const float2 sprite_size = sprite_info.size / constants.screen_size;
    const uint4 sprite_color_int = (sprite_info.color.xxxx >> uint4(0, 8, 16, 24)) & uint(0xFF).xxxx;
    const float4 sprite_color = float4(sprite_color_int) / 255.0;
    
    float2 rectangle_offset = float2(0.0, 0.0);
    if (input.vertex_id == 0)
    {
        rectangle_offset = float2(-1.0, -1.0);
    }
    else if (input.vertex_id == 1)
    {
        rectangle_offset = float2(1.0, 1.0);
    }
    else if (input.vertex_id == 2)
    {
        rectangle_offset = float2(1.0, -1.0);
    }
    else if (input.vertex_id == 3)
    {
        rectangle_offset = float2(-1.0, -1.0);
    }
    else if (input.vertex_id == 4)
    {
        rectangle_offset = float2(1.0, 1.0);
    }
    else if (input.vertex_id == 5)
    {
        rectangle_offset = float2(-1.0, 1.0);
    }
    output.position = float4(sprite_position + rectangle_offset * sprite_size, 0.5, 1.0);
    const float2 rect_uv = rectangle_offset * 0.5 + float2(0.5f, 0.5f);
    output.uv = lerp(sprite_info.src_rect.xy, sprite_info.src_rect.xy + sprite_info.src_rect.zw, rect_uv);
    output.color = sprite_color;
    output.texture_id = sprite_info.texture_id;

    return output;
}

PSOutput PS(VSVarying input)
{
    PSOutput output;

    output.color = input.color;
    if (input.texture_id != 0xFFFFFFFF)
    {
        output.color *= lgx::textures_2d[NonUniformResourceIndex(input.texture_id)].Sample(lgx::samplers[lgx::linear_clamp], input.uv);
    }

    return output;
}

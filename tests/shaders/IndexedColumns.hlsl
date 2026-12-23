#include <lutra-gfx/Bindless.hlsli>

[[vk::push_constant]]
struct
{
    uint vertex_buffer;
} constants;

LGX_STORAGE_BUFFERS StructuredBuffer<float2> vertex_buffers[];

float4 VS(uint vertex_id : SV_VertexID, uint instance_id : SV_InstanceID) : SV_Position
{
    const float column_width = 0.5;
    const float2 position = vertex_buffers[constants.vertex_buffer][vertex_id];
    return float4(position.x + column_width * instance_id, position.y, 0.5, 1.0);
}

float4 PS() : SV_Target0
{
    return float4(1.0, 0.0, 0.0, 1.0);
}

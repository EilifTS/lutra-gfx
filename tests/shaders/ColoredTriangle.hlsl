[[vk::push_constant]]
struct
{
    float4 color;
    float depth;
    bool is_counterclockwise;
} constants;

float4 VS(uint vertex_id : SV_VertexID) : SV_Position
{
    // One triangle that covers the screen. The y axis points down, so the vertices go clockwise in this order.
    const uint corner = constants.is_counterclockwise ? 2 - vertex_id : vertex_id;
    return float4(corner == 1 ? 3.0 : -1.0, corner == 2 ? 3.0 : -1.0, constants.depth, 1.0);
}

float4 PS() : SV_Target0
{
    return constants.color;
}

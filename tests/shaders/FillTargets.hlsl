struct PSOutput
{
    float4 color : SV_Target0;
    float4 normal : SV_Target1;
};

float4 VS(uint vertex_id : SV_VertexID) : SV_Position
{
    // One triangle that covers the screen
    return float4(vertex_id == 1 ? 3.0 : -1.0, vertex_id == 2 ? 3.0 : -1.0, 0.5, 1.0);
}

PSOutput PS()
{
    PSOutput output;
    output.color = float4(1.0, 0.0, 0.2, 0.4);
    output.normal = float4(-2.0, 0.5, 100.0, 1.0);
    return output;
}

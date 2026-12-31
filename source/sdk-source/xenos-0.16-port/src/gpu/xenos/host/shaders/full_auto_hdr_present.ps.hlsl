// Full Auto HDR output: the finished SDR frame (game and Guide) mapped to scRGB, plus the
// Guide's calibration squares, which are drawn in absolute nits so they test the display itself.
cbuffer Constants : register(b0) {
  float paper_white;  // nits for SDR white in the middle of the range
  float black_floor;  // nits added to black
  float peak;         // brightest nits the player's display shows
  float saturation;   // 1 is the game's own colour
  float3 test;        // calibration squares: left, top and side in pixels; side 0 = none
  float unused;
};
Texture2D<float4> source : register(t0);

float3 ToLinear(float3 c) {
  return lerp(pow(max((c + 0.055) / 1.055, 0.0), 2.4), c / 12.92, step(c, 0.04045));
}

float4 main(float4 position : SV_Position) : SV_Target {
  if (test.z > 0.0) {
    const float2 p = position.xy - test.xy;
    const float pitch = test.z * 1.2;
    const float index = floor(p.y / pitch);
    const float2 q = float2(p.x, p.y - index * pitch);
    if (index >= 0.0 && index < 3.0 && q.x >= 0.0 && q.x < test.z && q.y < test.z) {
      const float2 d = q / test.z - 0.5;
      const bool mark = abs(length(d) - 0.32) < 0.045 || abs(d.x) + abs(d.y) < 0.17;
      float nits;
      if (index < 0.5) {
        nits = mark ? peak : 10000.0;  // peak: the logo vanishes once both are clipped
      } else if (index < 1.5) {
        nits = mark ? paper_white * 0.25 : paper_white;  // how white in menus will look
      } else {
        // black: a faint detail (8 of 255) exactly as the game would show it, on true black
        nits = mark ? black_floor + (paper_white - black_floor) * 0.00243 : 0.0;
      }
      return float4((nits / 80.0).xxx, 1.0);
    }
  }
  const float3 c = saturate(source.Load(int3(int2(position.xy), 0)).rgb);
  float3 value = ToLinear(c);
  const float luma = dot(value, float3(0.2126, 0.7152, 0.0722));
  value = saturate(lerp(luma.xxx, value, saturation));
  // Only the brightest parts of the picture reach up toward the peak.
  const float highlight = pow(max(value.r, max(value.g, value.b)), 8.0);
  const float scale = 1.0 + (max(peak / paper_white, 1.0) - 1.0) * highlight;
  const float3 nits = min(black_floor + (paper_white - black_floor) * value * scale, peak);
  return float4(nits / 80.0, 1.0);
}

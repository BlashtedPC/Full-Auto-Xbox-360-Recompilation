uint32_t SessionSearchById014(const uint8_t* buf) {
  if (const auto result = RequireVersion()) return result;
  const auto count = Load32(buf + 4);
  const auto addr = Load32(buf + 8);
  const auto out_size = Load32(buf + 12);
  const auto out_addr = Load32(buf + 16);
  constexpr uint32_t stride = 0x5C;
  if (!count || count > 8 || out_size > UINT32_MAX - out_addr) return 0x80070057u;
  if (out_size < 8 + stride) return 0x8007007Au;
  const auto* ids = full_auto::GuestAddress(addr, count * 8);
  auto* out = full_auto::GuestOutput(out_addr, out_size);
  if (!ids || !out) return 0x80070057u;
  Store32(out, 0);
  Store32(out + 4, 0);
  const auto limit = std::min(count, (out_size - 8) / stride);
  std::vector<json> found;
  std::vector<std::string> seen;
  for (uint32_t i = 0; i < count && found.size() < limit; ++i) {
    const auto id = Hex(ids + i * 8, 8);
    if (std::find(seen.begin(), seen.end(), id) != seen.end()) continue;
    seen.push_back(id);
    const auto response = Api("GET", "/api/sessions/" + id);
    if (response.status != 200) continue;
    try {
      auto session = json::parse(response.body).at("session");
      if (!gate::Compatible(session, TitleId())) continue;
      const auto raw = session.value("info", "");
      if (raw.size() != 120 || raw.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos ||
          Unhex(raw.substr(0, 16)) != Unhex(id)) continue;
      found.push_back(std::move(session));
    } catch (const json::exception&) {}
  }
  const auto n = static_cast<uint32_t>(found.size());
  const auto result_base = out_addr + 8;
  ResultSpace space{result_base + n * stride, out_addr + out_size};
  for (uint32_t i = 0; i < n; ++i) {
    WriteSearchResult(found[i], result_base + i * stride, space, nullptr, 0, nullptr, 0);
  }
  Store32(out, n);
  Store32(out + 4, n ? result_base : 0);
  return kSuccess;
}

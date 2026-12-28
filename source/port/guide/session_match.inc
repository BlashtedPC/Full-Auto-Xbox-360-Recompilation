// Filter real hosted sessions by the game's XGI context filters.
bool MatchesSearchContexts(const json& session, const uint8_t* filters, uint32_t count, uint32_t required_players) {
  if (!session.is_object()) return false;
  auto read_u32 = [](const json& object, const char* key, uint32_t& out) {
    const auto field = object.find(key);
    if (field == object.end()) { out = 0; return true; }
    if (!field->is_number_integer()) return false;
    if (!field->is_number_unsigned() && field->get<int64_t>() < 0) return false;
    const auto number = field->get<uint64_t>();
    if (number > UINT32_MAX) return false;
    out = static_cast<uint32_t>(number);
    return true;
  };
  uint32_t flags, capacity, occupied;
  const auto progress = session.find("in_progress");
  if ((progress != session.end() && !progress->is_boolean()) ||
      !read_u32(session, "flags", flags) ||
      !read_u32(session, "slots_public", capacity) ||
      !read_u32(session, "filled_public", occupied)) return false;
  if (progress != session.end() && progress->get<bool>() && (flags & 0x400u)) {
    return false;
  }

  if (occupied >= capacity || capacity - occupied < required_players) {
    return false;
  }
  if (!count) {
    return true;
  }
  if (!filters) return false;
  const auto contexts = session.find("contexts");
  for (uint32_t index = 0; index < count; ++index) {
    const auto id = Load32(filters + index * 8);
    const auto wanted = Load32(filters + index * 8 + 4);
    if (id && (contexts == session.end() || !contexts->is_array() ||
        std::none_of(contexts->begin(), contexts->end(), [&](const auto& context) {
          uint32_t context_id, context_value;
          return context.is_object() && read_u32(context, "id", context_id) &&
                 read_u32(context, "value", context_value) && context_id == id &&
                 context_value == wanted;
        }))) {
      return false;
    }
  }
  return true;
}


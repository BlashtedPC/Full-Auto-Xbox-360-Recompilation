function(full_auto_patch_version_gate var)
  set(s "${${var}}")
  string(PREPEND s [====[#include "full_auto_version_gate.h"
]====])
  set(old [====[// Registers (or refreshes)]====])
  set(new [====[namespace gate = full_auto::version_gate;

uint32_t RequireVersion(std::string* error = nullptr) {
  const auto decision = gate::CheckForOnlinePlay();
  if (decision == gate::Decision::Allow) return kSuccess;
  if (error) *error = decision == gate::Decision::Update ? gate::kUpdate : gate::kUnavailable;
  else gate::SetNotice(decision);
  return decision == gate::Decision::Update ? 1150 : 1231;
}

// Registers (or refreshes)]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 0 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[  const auto r = Api("POST", "/api/sessions", body);]====])
  set(new [====[  body["contexts"] = gate::PublishContexts(body["contexts"]);
  const auto r = Api("POST", "/api/sessions", body);]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 1 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[  uint8_t* nonce = At(Load32(buf + 0x18));]====])
  set(new [====[  if (gate::IsOnlineCreate(flags, (flags & 1) ? nullptr : info)) {
    if (const auto result = RequireVersion()) return result;
  } else {
    return 0x80004001u;  // Dispatch delegates non-online creates to the original path.
  }
  uint8_t* nonce = At(Load32(buf + 0x18));]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 2 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[  } else if (info) {
    std::memcpy(s.info, info, 60);
  }
  std::lock_guard lock(g_mutex);]====])
  set(new [====[  } else {
    // Do not permit a cached guest invite or an address supplied directly to
    // XSessionCreate to bypass discovery's compatibility filter.
    if (!info || (info[0] & 0xF0) != 0x80) return 0x80070057u;
    const auto id = Hex(info, 8);
    const auto response = Api("GET", "/api/sessions/" + id);
    if (response.status != 200) return 1231;
    const auto doc = json::parse(response.body, nullptr, false);
    if (!doc.is_object() || !doc.contains("session")) return 0x80070057u;
    const auto& remote = doc["session"];
    if (!gate::Compatible(remote, TitleId()) || !remote.contains("info") ||
        !remote["info"].is_string() || remote["info"] != Hex(info, 60))
      return 1150;
    std::memcpy(s.info, info, 60);
  }
  std::lock_guard lock(g_mutex);]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 3 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[        if (signed_in) return Complete(ctx, overlapped, SessionCreate(buf));]====])
  set(new [====[        if (signed_in && ctx.r7.u32 >= 0x1C && full_auto::GuestAddress(ctx.r6.u32, 0x1C)) {
          const auto flags = Load32(buf + 4);
          const auto* candidate = (flags & 1) ? nullptr : full_auto::GuestAddress(Load32(buf + 0x14), 60);
          if (gate::IsOnlineCreate(flags, candidate)) return Complete(ctx, overlapped, SessionCreate(buf));
          return CallOriginal(original, ctx, base);
        }
        if (signed_in) return Complete(ctx, overlapped, 0x80070057u);]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 4 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[uint32_t SessionSearch(const uint8_t* buf, uint32_t io_size) {]====])
  set(new [====[uint32_t SessionSearch(const uint8_t* buf, uint32_t io_size) {
  if (const auto result = RequireVersion()) return result;]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 5 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[        if (!entry.is_object()) return true;]====])
  set(new [====[        if (!gate::Compatible(entry, TitleId())) return true;]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 6 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[uint32_t SessionSearchById(const uint8_t* buf) {]====])
  set(new [====[uint32_t SessionSearchById(const uint8_t* buf) {
  if (const auto result = RequireVersion()) return result;]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 7 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[  if (!session.is_object()) {]====])
  set(new [====[  if (!gate::Compatible(session, TitleId())) {]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 8 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[bool AcceptInvite(const std::string& session_id, uint64_t inviter, std::string* error) {]====])
  set(new [====[bool AcceptInvite(const std::string& session_id, uint64_t inviter, std::string* error) {
  if (RequireVersion(error)) return false;]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 9 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[    const auto info = DecodeInviteSessionInfo(session_id, session.value("info", ""));]====])
  set(new [====[    if (!gate::Compatible(session, TitleId())) {
      if (error) *error = "This Full Auto lobby uses a different version. Ask the host to update.";
      return false;
    }
    const auto info = DecodeInviteSessionInfo(session_id, session.value("info", ""));]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 10 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[    for (const json& c : s.value("contexts", json::array())) contexts.push_back({c.value("id", 0u), c.value("value", 0u)});]====])
  set(new [====[    for (const json& c : s.value("contexts", json::array())) {
      if (auto valid = gate::GuestContext(c)) contexts.push_back(*valid);
    }]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 11 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(old [====[        // A server that leaves the flags out: every listed session counts.]====])
  set(new [====[        if (!gate::Compatible(s, TitleId())) continue;
        // A server that leaves the flags out: every compatible listed session counts.]====])
  string(FIND "${s}" "${old}" marker)
  if(marker LESS 0)
    message(FATAL_ERROR "Full Auto version gate bridge marker 12 changed")
  endif()
  string(LENGTH "${old}" anchor_length)
  math(EXPR suffix_at "${marker}+${anchor_length}")
  string(SUBSTRING "${s}" ${suffix_at} -1 suffix)
  string(FIND "${suffix}" "${old}" duplicate)
  if(NOT duplicate EQUAL -1)
    message(FATAL_ERROR "Multiple exact Full Auto version-bridge anchors; refused to patch")
  endif()
  string(REPLACE "${old}" "${new}" s "${s}")
  set(${var} "${s}" PARENT_SCOPE)
endfunction()

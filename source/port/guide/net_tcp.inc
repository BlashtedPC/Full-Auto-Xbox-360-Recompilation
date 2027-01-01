// Included in the RexLiveless network translation unit so these use its socket table.
extern "C" REX_FUNC(__imp__NetDll_listen) {
  auto socket = SockArg(ctx, 1);
  if (!socket) {
    return Return(ctx, kSocketError);
  }
  if (listen(socket->fd, ctx.r5.s32) != 0) {
    t_last_error = NativeError();
    return Return(ctx, kSocketError);
  }
  Return(ctx, 0);
}

extern "C" REX_FUNC(__imp__NetDll_accept) {
  auto socket = SockArg(ctx, 1);
  if (!socket) {
    return Return(ctx, kSocketError);
  }
  const auto address = ctx.r5.u32;
  auto* addr_length = full_auto::GuestOutput(ctx.r6.u32, sizeof(uint32_t));
  if (address && (!addr_length || Load32(addr_length) < 16 || !full_auto::GuestOutput(address, 16))) {
    t_last_error = kWsaEInval;
    return Return(ctx, kSocketError);
  }
  sockaddr_in peer{};
#ifdef _WIN32
  int length = sizeof(peer);
#else
  socklen_t length = sizeof(peer);
#endif
  const auto fd = accept(socket->fd, reinterpret_cast<sockaddr*>(&peer), &length);
  if (fd == kBadNative) {
    t_last_error = NativeError();
    return Return(ctx, kSocketError);
  }
  if (address) {
    // The title knows other players by their token addresses, not the real ones.
    uint32_t from = ntohl(peer.sin_addr.s_addr);
    {
      const uint32_t ip = peer.sin_addr.s_addr;
      std::lock_guard peers_lock(g_peers_mutex);
      for (const auto& [token, other] : g_peers) {
        if (other.observed_ip == ip || other.addr.ina == ip || other.addr.ina_online == ip ||
            (IsLocalAddress(ip) && IsLocalAddress(other.addr.ina))) {
          from = token;
          break;
        }
      }
    }
    WriteAddr(address, from, ntohs(peer.sin_port));
    Store32(addr_length, 16);
  }
  auto accepted = std::make_shared<Sock>();
  accepted->fd = fd;
  accepted->type = 1;
  accepted->nonblocking = socket->nonblocking;
  if (address) {
    std::lock_guard peers_lock(g_peers_mutex);
    if (const auto other = g_peers.find(Load32(full_auto::GuestOutput(address, 16) + 4)); other != g_peers.end())
      other->second.voice_tcp = accepted;
  }
  std::lock_guard lock(g_socks_mutex);
  const auto handle = g_next_handle;
  g_next_handle += 4;
  g_socks.emplace(handle, std::move(accepted));
  Return(ctx, handle);
}

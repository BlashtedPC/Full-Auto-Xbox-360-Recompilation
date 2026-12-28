#pragma once
#include <cstdint>
namespace full_auto::stock_record {
void WithdrawLocalStockNativeEvidence(std::uint64_t runtime_epoch) noexcept;
// Guest title thread only, after original stock Home owner/card gate.
void ObserveNativeStockHome(std::uint32_t scene) noexcept;
void OriginalPrimary(std::uint32_t slot,std::uint32_t mask,std::uint32_t out,std::uint32_t status) noexcept;
void BeforeOpen(std::uint32_t site,std::uint32_t data,std::uint32_t flags,std::uint32_t async) noexcept;
void AfterOpen(std::uint32_t site,std::uint32_t status,std::uint32_t assoc) noexcept;
void BeforeRead(std::uint32_t site,std::uint32_t handle,std::uint32_t bytes,
                std::uint32_t buffer,std::uint32_t iosb,std::uint32_t offset) noexcept;
void AfterRead(std::uint32_t site,std::uint32_t status) noexcept;
}
bool FullAutoBeginLocalStockRead(std::uint32_t site,std::uint32_t handle,std::uint32_t buffer,
                                std::uint32_t bytes,std::uint32_t overlapped) noexcept;
void FullAutoEndLocalStockRead() noexcept;
void FullAutoBeginLocalStockParser(std::uint32_t site,std::uint32_t buffer,std::uint32_t target) noexcept;
void FullAutoEndLocalStockParser(std::uint32_t accepted) noexcept;
struct PPCContext;
void FullAutoLocalStockStartPre(PPCContext& c);
void FullAutoLocalStockStartPost(PPCContext& c);


void FullAutoStockDisplayFinishPre(PPCContext&);
void FullAutoStockDisplayFinishPost(PPCContext&);

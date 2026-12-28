#pragma once
#include "bound_stock_collection.h"
#include "local_race_card_lifecycle.h"
namespace full_auto::progression_qa {
// Source-to-Guide adapter. The live title continues to own the proof.
// It cannot issue online ranks, award progress, or change a player's save.
inline bool PublishOwnedStockDisplay(LocalRaceCardLifecycle& lifecycle,
    const ProfileAssociationFence::Ticket& viewer, IdRevision read_receipt,
    BoundStockCollection& pending, BoundStockCollection::Activated active) {
  if(!read_receipt.value || active.scope!=viewer.local.Native()) {
    pending.Clear();
    return false;
  }
  auto data=pending.Take(active);
  if(!data)return false;
  return lifecycle.Deliver(viewer,read_receipt,std::move(data->snapshot),
      std::move(data->lease),data->read.file,data->read.token,data->read.buffer,
      data->selected,data->normalized_bytes);
}
}
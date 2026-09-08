#pragma once

#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/Data/NpcCommerceCatalog.h"
#include "TW2012/Zone/NpcInteractionState.h"

namespace Shine::TW2012::Zone {

[[nodiscard]] Result<Protocol::Frame> BuildNpcMerchantMenuFrame(
    const PendingNpcInteraction& interaction,
    const Data::NpcCommerceCatalog& catalog);

}

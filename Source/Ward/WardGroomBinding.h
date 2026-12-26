#pragma once

// エディター用。エンジンの版に応じて利用可能な公開APIを優先する。
namespace WardGroomBinding
{
template<class Groom, class Slot, class Store>
auto Write(Groom &asset, const Slot &slot, Store, int)
    -> decltype(asset.GetHairGroupsMaterials().Add(slot),
                asset.GetHairGroupsRendering()[0].MaterialSlotName = slot.SlotName, bool())
{
    asset.GetHairGroupsMaterials().Add(slot);
    asset.GetHairGroupsRendering()[0].MaterialSlotName = slot.SlotName;
    return true;
}

template<class Groom, class Slot, class Store>
auto Write(Groom &asset, const Slot &slot, Store, long)
    -> decltype(asset.SetHairGroupsMaterials(asset.GetHairGroupsMaterials()),
                asset.SetHairGroupsRendering(asset.GetHairGroupsRendering()), bool())
{
    auto materials = asset.GetHairGroupsMaterials();
    auto rendering = asset.GetHairGroupsRendering();
    materials.Add(slot);
    rendering[0].MaterialSlotName = slot.SlotName;
    asset.SetHairGroupsMaterials(materials);
    asset.SetHairGroupsRendering(rendering);
    return true;
}

template<class Groom, class Slot, class Store>
bool Write(Groom &asset, const Slot &slot, Store store, ...)
{
    return store(asset, slot);
}

template<class Groom, class Slot, class Store>
bool Bind(Groom &asset, const Slot &slot, Store store)
{
    if (!asset.GetHairGroupsRendering().IsValidIndex(0) || !Write(asset,slot,store,0)) return false;
    const auto &groups = asset.GetHairGroupsRendering();
    if (!groups.IsValidIndex(0) || groups[0].MaterialSlotName != slot.SlotName) return false;
    for (const auto &entry : asset.GetHairGroupsMaterials())
        if (entry.SlotName == slot.SlotName && entry.Material == slot.Material) return true;
    return false;
}
}

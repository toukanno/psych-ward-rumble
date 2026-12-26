#include "../Source/Ward/WardGroomBinding.h"
#include <cassert>
#include <vector>

namespace
{
struct MaterialSlot { int SlotName, Material; };
struct Rendering { int MaterialSlotName; };
template<class Element>
struct Array : std::vector<Element>
{
    bool IsValidIndex(int i) const { return i>=0 && static_cast<unsigned>(i)<this->size(); }
    void Add(const Element &entry) { this->push_back(entry); }
};
struct ReadOnly
{
    Array<MaterialSlot> slots;
    Array<Rendering> groups;
    ReadOnly() { groups.Add({0}); }
    const auto &GetHairGroupsMaterials() const { return slots; }
    const auto &GetHairGroupsRendering() const { return groups; }
};
struct PublicSetters : ReadOnly
{
    int calls=0;
    void SetHairGroupsMaterials(const Array<MaterialSlot> &x) { slots=x; ++calls; }
    void SetHairGroupsRendering(const Array<Rendering> &x) { groups=x; ++calls; }
};
struct Editable : PublicSetters
{
    auto &GetHairGroupsMaterials() { return slots; }
    auto &GetHairGroupsRendering() { return groups; }
};
struct PrivateSetters : ReadOnly
{
private:
    void SetHairGroupsMaterials(const Array<MaterialSlot> &);
    void SetHairGroupsRendering(const Array<Rendering> &);
};
}

int main()
{
    // 参照、公開setter、型検査済みの代替処理の順に選択する。
    const MaterialSlot slot{17,42};
    int alternative=0;
    auto store=[&](ReadOnly &g, const MaterialSlot &s) {
        ++alternative;
        g.slots.Add(s);
        g.groups[0].MaterialSlotName=s.SlotName;
        return true;
    };
    Editable edit;
    assert(WardGroomBinding::Bind(edit,slot,store));
    assert(edit.calls==0 && alternative==0 && edit.slots.size()==1);
    PublicSetters setters;
    assert(WardGroomBinding::Bind(setters,slot,store));
    assert(setters.calls==2 && alternative==0 && setters.slots.size()==1);
    PrivateSetters hidden;
    assert(WardGroomBinding::Bind(hidden,slot,store));
    assert(alternative==1 && hidden.slots.size()==1);
    ReadOnly missing;
    assert(!WardGroomBinding::Bind(missing,slot,[](auto &,const auto &) { return false; }));
    assert(!WardGroomBinding::Bind(missing,slot,[](auto &,const auto &) { return true; }));
    missing.groups.clear();
    assert(!WardGroomBinding::Bind(missing,slot,store) && alternative==1);
    edit.groups.clear();
    assert(!WardGroomBinding::Bind(edit,slot,store) && edit.slots.size()==1);
}

#pragma once

#include "xlink2/xlink2GroupTable.h"
#include "xlink2/xlink2IEventCallbackELink.h"
#include "xlink2/xlink2OneEmitterMgr.h"
#include "xlink2/xlink2System.h"
#include "xlink2/xlink2UserInstance.h"

namespace sead::ptcl {
class PtclSystem;
}

namespace xlink2 {
class UserResourceELink;
class UserInstanceELink;
class AssetExecutorELink;
class EventELink;

static sead::SafeString sModuleNameELink {"ELink2"};
static sead::SafeString sORIconStringELink {""};

class SystemELink : public System {
    SEAD_SINGLETON_DISPOSER(SystemELink)

public:
    static ILockProxy* sLockProxy;

    SystemELink() = default;
    ~SystemELink() override;

    void setPtclSystemState();

    void initialize(sead::ptcl::PtclSystem*, sead::Heap*, sead::Heap*, u32, ILockProxy*);

    UserInstanceELink* createUserInstance(const UserInstance::CreateArg&, sead::Heap*, u32);
    UserResource* createUserResource(User*, sead::Heap*) override;

    void allocHandle(sead::Heap* heap) override;
    AssetExecutor* allocAssetExecutor(Event* event) override;

    u32 getResourceVersion() const override;
    sead::SafeString* getModuleName() const override;

#ifdef SEAD_DEBUG
    void genMessage(sead::hostio::Context* ctx) override;
    void listenPropertyEvent(const sead::hostio::PropertyEvent* property_event) override;
#else
    void genMessage([[maybe_unused]] sead::hostio::Context* ctx);
    void listenPropertyEvent([[maybe_unused]] const sead::hostio::PropertyEvent* property_event);
#endif

    const sead::SafeString* getORIconString();

    Event* getEventFromPool_(u32 idx) const override;

    void preDrawInformation_([[maybe_unused]] sead::TextWriter* text_writer) const override;
    void postDrawInformation_([[maybe_unused]] sead::TextWriter* text_writer) const override;

    void
    drawInformationSystemDetail_([[maybe_unused]] sead::TextWriter* text_writer) const override;
    void drawInformationEvent_([[maybe_unused]] sead::TextWriter* text_writer) const override;

    void makeDebugAssetInformationString(s32, sead::BufferedSafeString*, sead::BufferedSafeString&,
                                         const sead::SafeString&, Event*, AssetExecutorELink*,
                                         bool) const;

    u32 getUserParamNum() const override;
    ILockProxy* getModuleLockObj() const override;

    IEventCallbackELink* getEventCallback() const { return mEventCallback; }

    GroupTable* getGroupTable() const { return mGroupTable; }
    OneEmitterMgr* getOneEmitterMgr() { return &mOneEmitterMgr; }
    sead::ptcl::PtclSystem* getPtclSystem() const { return mPtclSystem; }

private:
    sead::ptcl::PtclSystem* mPtclSystem {};  // 0x7f8
    EventELink* mpEventPool {};              // 0x800
    IEventCallbackELink* mEventCallback {};  // 0x808
    GroupTable* mGroupTable {};              // 0x810
    u32 _0x818[19];                          // 0x818 (cached sead::ptcl::PtclSystem state)
    OneEmitterMgr mOneEmitterMgr;            // 0x870
    bool _0x52480 {true};                    // 0x52480
    bool mIsAllocatedLock {false};           // 0x52481
};
static_assert(sizeof(SystemELink) == 0x52490, "xlink2::SystemELink size mismatch");

}  // namespace xlink2
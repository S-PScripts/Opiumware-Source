#pragma once

#include <atomic>
#include <mutex>
#include <queue>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach/vm_region.h>
#include <curl/curl.h>
#include <filesystem>
#include "dependencies/zstd/lib/zstd.h"
#include "dependencies/openssl/buffer.h"
#include "dependencies/openssl/hmac.h"
#include "dependencies/openssl/evp.h"
#include "dependencies/openssl/sha.h"
#include "dependencies/openssl/rand.h"
#include "structs.hpp"

bool Frontmost(const char *AppName);

std::mutex InitMutex;
std::mutex LuaMutex;
std::mutex ConnectionsMutex;
std::mutex HookMutex;
std::mutex SocketMutex;
std::mutex TeleportQueueMutex;
std::mutex OthMutex;
std::deque<std::string> ScriptQueue;
std::queue<std::string> TeleportQueue;
std::unordered_map<uintptr_t, std::unordered_map<std::string, std::pair<int, int>>> CallbackMap;
std::unordered_map<int, std::shared_ptr<Structures::WSConnection>> WSConnections;
std::unordered_set<lua_State*> HookThreads;
std::unordered_map<lua_State*, lua_State*> OriginalThreads;
std::unordered_map<Structures::LiveThreadRef *, int> SignalHookMap;
static std::string ExecutorIdentifier = OBF("Opiumware");
static std::string ExecutorVersion = OBF("v2.3.0");
static std::string Identifier = OBF("=Opiumware");
static uintptr_t MaxCapabilities = 0xFFFFFFFFFFFFFFFF;
std::atomic<lua_State *> MainThread = nullptr;
std::atomic<uintptr_t> DataModel = 0;
std::atomic<uintptr_t> ScriptContext = 0;
bool DesyncEnabled = false;
std::atomic<int> NextConnectionId = 1;
int RBXScriptConnectionTag = -1;
int InstanceTag = -1;
std::atomic<bool> Teleported = false;
bool OverrideMalicious = false;
std::string SpoofedHWID;
static std::string AutoExecute = std::string(CALL(&getenv, OBF("HOME"))) + OBF("/Opiumware/autoexec");
static std::string WorkspacePath = std::string(CALL(&getenv, OBF("HOME"))) + OBF("/Opiumware/workspace");
std::unordered_set<LuaTable *> OpiumwareThreads;
std::unordered_map<int, int> CommunicationChannelMap;
std::unordered_map<Closure *, Closure *> NewCClosureMap;
std::unordered_map<Closure *, Closure *> ClosureHookMap;

enum ClosureType
{
    LClosure,
    CClosure,
    NewCClosure
};

// clang-format off

static const std::unordered_map<int, std::string> StatusMessages = {
	{100, OBF("Continue")},
	{101, OBF("Switching Protocols")},
	{102, OBF("Processing")},
	{103, OBF("Early Hints")},
	{200, OBF("OK")},
	{201, OBF("Created")},
	{202, OBF("Accepted")},
	{203, OBF("Non-Authoritative Information")},
	{204, OBF("No Content")},
	{205, OBF("Reset Content")},
	{206, OBF("Partial Content")},
	{207, OBF("Multi-Status")},
	{208, OBF("Already Reported")},
	{226, OBF("IM Used")},
	{300, OBF("Multiple Choices")},
	{301, OBF("Moved Permanently")},
	{302, OBF("Found")},
	{303, OBF("See Other")},
	{304, OBF("Not Modified")},
	{305, OBF("Use Proxy")},
	{306, OBF("Switch Proxy")},
	{307, OBF("Temporary Redirect")},
	{308, OBF("Permanent Redirect")},
	{400, OBF("Bad Request")},
	{401, OBF("Unauthorized")},
	{402, OBF("Payment Required")},
	{403, OBF("Forbidden")},
	{404, OBF("Not Found")},
	{405, OBF("Method Not Allowed")},
	{406, OBF("Not Acceptable")},
	{407, OBF("Proxy Authentication Required")},
	{408, OBF("Request Timeout")},
	{409, OBF("Conflict")},
	{410, OBF("Gone")},
	{411, OBF("Length Required")},
	{412, OBF("Precondition Failed")},
	{413, OBF("Payload Too Large")},
	{414, OBF("URI Too Long")},
	{415, OBF("Unsupported Media Type")},
	{416, OBF("Range Not Satisfiable")},
	{417, OBF("Expectation Failed")},
	{418, OBF("I'm a teapot")},
	{421, OBF("Misdirected Request")},
	{422, OBF("Unprocessable Entity")},
	{423, OBF("Locked")},
	{424, OBF("Failed Dependency")},
	{425, OBF("Too Early")},
	{426, OBF("Upgrade Required")},
	{428, OBF("Precondition Required")},
	{429, OBF("Too Many Requests")},
	{431, OBF("Request Header Fields Too Large")},
	{451, OBF("Unavailable For Legal Reasons")},
	{500, OBF("Internal Server Error")},
	{501, OBF("Not Implemented")},
	{502, OBF("Bad Gateway")},
	{503, OBF("Service Unavailable")},
	{504, OBF("Gateway Timeout")},
	{505, OBF("HTTP Version Not Supported")},
	{506, OBF("Variant Also Negotiates")},
	{507, OBF("Insufficient Storage")},
	{508, OBF("Loop Detected")},
	{510, OBF("Not Extended")},
	{511, OBF("Network Authentication Required")}};

static const std::vector<std::string> RobloxServices = {
    OBF("AchievementService"),
    OBF("AdService"),
    OBF("AnalyticsService"),
    OBF("AnimationClipProvider"),
    OBF("AppLifecycleObserverService"),
    OBF("AppStorageService"),
    OBF("AssetService"),
    OBF("AudioFocusService"),
    OBF("AvatarChatService"),
    OBF("AvatarCreationService"),
    OBF("AvatarEditorService"),
    OBF("BadgeService"),
    OBF("BrowserService"),
    OBF("CSGDictionaryService"),
    OBF("CaptureService"),
    OBF("ChangeHistoryService"),
    OBF("Chat"),
    OBF("CollectionService"),
    OBF("CommerceService"),
    OBF("ContentProvider"),
    OBF("ContextActionService"),
    OBF("ControllerService"),
    OBF("CookiesService"),
    OBF("CreatorStoreService"),
    OBF("Debris"),
    OBF("EditableService"),
    OBF("EventIngestService"),
    OBF("ExperienceAuthService"),
    OBF("ExperienceNotificationService"),
    OBF("ExperienceService"),
    OBF("ExperienceStateCaptureService"),
    OBF("FaceAnimatorService"),
    OBF("FacialAgeEstimationService"),
    OBF("FilteredSelection"),
    OBF("FriendService"),
    OBF("GamePassService"),
    OBF("GamepadService"),
    OBF("GenerationService"),
    OBF("GenericChallengeService"),
    OBF("GeometryService"),
    OBF("GroupService"),
    OBF("GuiService"),
    OBF("GuidRegistryService"),
    OBF("HapticService"),
    OBF("HeapProfilerService"),
    OBF("HeatmapService"),
    OBF("HttpRbxApiService"),
    OBF("HttpService"),
    OBF("IXPService"),
    OBF("InsertService"),
    OBF("Instance"),
    OBF("JointsService"),
    OBF("KeyboardService"),
    OBF("KeyframeSequenceProvider"),
    OBF("Lighting"),
    OBF("LinkingService"),
    OBF("LocalizationService"),
    OBF("LodDataService"),
    OBF("LogService"),
    OBF("MarketplaceService"),
    OBF("MaterialService"),
    OBF("MemStorageService"),
    OBF("MeshContentProvider"),
    OBF("MessageBusService"),
    OBF("MicroProfilerService"),
    OBF("ModerationService"),
    OBF("MouseService"),
    OBF("NetworkClient"),
    OBF("NonReplicatedCSGDictionaryService"),
    OBF("NotificationService"),
    OBF("PathfindingService"),
    OBF("PermissionsService"),
    OBF("PhysicsService"),
    OBF("PlatformCloudStorageService"),
    OBF("PlatformFriendsService"),
    OBF("PlayerEmulatorService"),
    OBF("PlayerHydrationService"),
    OBF("PlayerViewService"),
    OBF("Players"),
    OBF("PointsService"),
    OBF("PolicyService"),
    OBF("ProximityPromptService"),
    OBF("RbxAnalyticsService"),
    OBF("RecommendationService"),
    OBF("ReplicatedFirst"),
    OBF("ReplicatedStorage"),
    OBF("RtMessagingService"),
    OBF("RunService"),
    OBF("RuntimeContentService"),
    OBF("RuntimeScriptService"),
    OBF("SafetyService"),
    OBF("ScriptContext"),
    OBF("ScriptProfilerService"),
    OBF("ScriptRegistrationService"),
    OBF("ScriptService"),
    OBF("Selection"),
    OBF("ServerScriptService"),
    OBF("ServerStorage"),
    OBF("SessionService"),
    OBF("SharedTableRegistry"),
    OBF("SocialService"),
    OBF("SolidModelContentProvider"),
    OBF("SoundService"),
    OBF("SpawnerService"),
    OBF("StarterGui"),
    OBF("StarterPack"),
    OBF("StarterPlayer"),
    OBF("Stats"),
    OBF("StylingService"),
    OBF("Teams"),
    OBF("TelemetryService"),
    OBF("TeleportService"),
    OBF("TestService"),
    OBF("TextBoxService"),
    OBF("TextChatService"),
    OBF("TextService"),
    OBF("ThirdPartyUserService"),
    OBF("TimerService"),
    OBF("TouchInputService"),
    OBF("TweenService"),
    OBF("UIDragDetectorService"),
    OBF("UserInputService"),
    OBF("UserService"),
    OBF("VRService"),
    OBF("VideoCaptureService"),
    OBF("VideoScreenCaptureService"),
    OBF("VideoService"),
    OBF("Visit"),
    OBF("VoiceChatService"),
    OBF("WebViewService"),
    OBF("Workspace")
};

static const std::vector<std::string> MaliciousFunctions =
{
    OBF("OpenVideosFolder"),
    OBF("OpenScreenshotsFolder"),
    OBF("GetRobuxBalance"),
    OBF("PerformPurchase"),
    OBF("PromptBundlePurchase"),
    OBF("PromptNativePurchase"),
    OBF("PromptProductPurchase"),
    OBF("PromptPurchase"),
    OBF("PromptThirdPartyPurchase"),
    OBF("Publish"),
    OBF("GetMessageId"),
    OBF("OpenBrowserWindow"),
    OBF("RequestInternal"),
    OBF("ExecuteJavaScript"),
    OBF("RequestAsync"),
    OBF("ToggleRecording"),
    OBF("TakeScreenshot"),
    OBF("HttpRequestAsync"),
    OBF("GetLast"),
    OBF("SendCommand"),
    OBF("GetAsync"),
    OBF("GetAsyncFullUrl"),
    OBF("MakeRequest"),
    OBF("AddCoreScriptLocal"),
    OBF("SaveScriptProfilingData"),
    OBF("GetUserSubscriptionDetailsInternalAsync"),
    OBF("GetUserSubscriptionStatusAsync"),
    OBF("PerformBulkPurchase"),
    OBF("PerformCancelSubscription"),
    OBF("PerformPurchaseV2"),
    OBF("PerformSubscriptionPurchase"),
    OBF("PerformSubscriptionPurchaseV2"),
    OBF("PrepareCollectiblesPurchase"),
    OBF("PromptBulkPurchase"),
    OBF("PromptCancelSubscription"),
    OBF("PromptCollectiblesPurchase"),
    OBF("PromptGamePassPurchase"),
    OBF("PromptNativePurchaseWithLocalPlayer"),
    OBF("PromptPremiumPurchase"),
    OBF("PromptRobloxPurchase"),
    OBF("PromptSubscriptionPurchase"),
    OBF("ReportAbuse"),
    OBF("ReportAbuseV3"),
    OBF("ReturnToJavaScript"),
    OBF("OpenNativeOverlay"),
    OBF("OpenWeChatAuthWindow"),
    OBF("EmitHybridEvent"),
    OBF("OpenUrl"),
    OBF("PostAsync"),
    OBF("PostAsyncFullUrl"),
    OBF("RequestLimitedAsync"),
    OBF("CaptureScreenshot"),
    OBF("CreatePostAsync"),
    OBF("DeleteCapture"),
    OBF("DeleteCapturesAsync"),
    OBF("GetCaptureFilePathAsync"),
    OBF("SaveCaptureToExternalStorage"),
    OBF("SaveCapturesToExternalStorageAsync"),
    OBF("GetCaptureUploadDataAsync"),
    OBF("RetrieveCaptures"),
    OBF("SaveScreenshotCapture"),
    OBF("Call"),
    OBF("GetProtocolMethodRequestMessageId"),
    OBF("GetProtocolMethodResponseMessageId"),
    OBF("PublishProtocolMethodRequest"),
    OBF("PublishProtocolMethodResponse"),
    OBF("Subscribe"),
    OBF("SubscribeToProtocolMethodRequest"),
    OBF("SubscribeToProtocolMethodResponse"),
    OBF("GetDeviceIntegrityToken"),
    OBF("GetDeviceIntegrityTokenYield"),
    OBF("NoPromptCreateOutfit"),
    OBF("NoPromptDeleteOutfit"),
    OBF("NoPromptRenameOutfit"),
    OBF("NoPromptSaveAvatar"),
    OBF("NoPromptSaveAvatarThumbnailCustomization"),
    OBF("NoPromptSetFavorite"),
    OBF("NoPromptUpdateOutfit"),
    OBF("PerformCreateOutfitWithDescription"),
    OBF("PerformRenameOutfit"),
    OBF("PerformSaveAvatarWithDescription"),
    OBF("PerformSetFavorite"),
    OBF("PerformUpdateOutfit"),
    OBF("PromptCreateOutfit"),
    OBF("PromptDeleteOutfit"),
    OBF("PromptRenameOutfit"),
    OBF("PromptSaveAvatar"),
    OBF("PromptSetFavorite"),
    OBF("PromptUpdateOutfit"),
    OBF("SetPurchasePromptIsShown"),
    OBF("BroadcastNotification"),
    OBF("GetCaptureSizeAsync"),
    OBF("PromptShareCapture"),
    OBF("GetCaptureStorageSizeAsync"),
    OBF("PromptSaveCapturesToGallery"),
    OBF("GetUserSubscriptionPaymentHistoryAsync"),
	OBF("SetAllowInventoryReadAccess"),
	OBF("PromptAllowInventoryReadAccess"),
	OBF("SignalCreateOutfitFailed"),
	OBF("SignalCreateOutfitPermissionDenied"),
	OBF("SignalDeleteOutfitFailed"),
	OBF("SignalDeleteOutfitPermissionDenied"),
	OBF("SignalRenameOutfitFailed"),
	OBF("SignalRenameOutfitPermissionDenied"),
	OBF("SignalSaveAvatarPermissionDenied"),
	OBF("SignalSetFavoriteFailed"),
	OBF("SignalSetFavoritePermissionDenied"),
	OBF("SignalUpdateOutfitFailed"),
	OBF("SignalUpdateOutfitPermissionDenied"),
};

static const std::unordered_set<std::string> DangerousExtensions = {
    OBF(".exe"), OBF(".com"), OBF(".scr"), OBF(".pif"), OBF(".cpl"), OBF(".msc"),
    OBF(".bat"), OBF(".cmd"), OBF(".ps1"), OBF(".psd1"),
    OBF(".vbs"), OBF(".vbe"), OBF(".js"), OBF(".jse"),
    OBF(".wsf"), OBF(".wsh"), OBF(".hta"), OBF(".scf"), OBF(".lnk"),
    OBF(".zip"), OBF(".rar"), OBF(".7z"), OBF(".cab"), OBF(".iso"), OBF(".img"),
    OBF(".xml"), OBF(".msi"), OBF(".msp"),
    OBF(".reg"), OBF(".inf"), OBF(".url"), OBF(".sh"), OBF(".dll"), OBF(".so"), 
    OBF(".dylib"), OBF(".jar"), OBF(".app"), OBF(".dmg"), OBF(".pkg"), OBF(".command"), OBF(".scpt")
};
// clang-format on

void SetIdentity(lua_State *L, uint32_t identity)
{
    L->userdata->identity = identity;

    uint32_t id = (identity == 0) ? 8 : identity;

    L->userdata->capabilities = Offsets::IdentityToCapabilities(&id) | 0x3FFFFFFFFFFF00LL;

    uintptr_t cap = Offsets::IdentityPropagator(L);
    *(uint32_t *)cap = L->userdata->identity;               // Current identity is %d
    *(uintptr_t *)(cap + 0x28) = L->userdata->capabilities; // loadstring() is not enabled above
    *(uint8_t *)((char *)L->userdata->SharedExtraSpace->ScriptContext + Offsets::ScriptContextHelperOffset + Offsets::RequireBypass) = 1;
}

int GetIdentity(lua_State *L)
{
    return L->userdata->identity;
}

void SetProtoCapabilities(Proto *proto)
{
    if (!proto)
        return;

    proto->userdata = &MaxCapabilities;
    for (int i = 0; i < proto->sizep; ++i)
        SetProtoCapabilities(proto->p[i]);
}

lua_State *GetGlobalState(uintptr_t ScriptContext)
{
    return DecryptLuaState(ScriptContext + Offsets::EncryptedStateOffset);
}

lua_State *GetDecryptedGlobalState(uintptr_t ScriptContext)
{
    return DecryptLuaState(ScriptContext);
}

bool OurThreadCaller(lua_State *L)
{
    if (OpiumwareThreads.empty())
        return false;

    return OpiumwareThreads.contains(L->gt);
}

bool IsValidPointerOld(void *ptr)
{
    uintptr_t addr = (uintptr_t)(ptr);
    return addr > 0x10000 && addr < 0x7fffffffffff;
}

bool IsValidPointer(void *ptr)
{
    if (!ptr || !IsValidPointerOld(ptr))
        return false;

    vm_address_t address = (vm_address_t)ptr;
    vm_address_t region_address = address;
    vm_size_t region_size = 0;

    vm_region_basic_info_data_64_t info{};
    mach_msg_type_number_t info_count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object_name = MACH_PORT_NULL;

    kern_return_t kr = CALL(&vm_region_64,
                            mach_task_self(),
                            &region_address,
                            &region_size,
                            VM_REGION_BASIC_INFO_64,
                            (vm_region_info_t)&info,
                            &info_count,
                            &object_name);

    if (kr != KERN_SUCCESS)
        return false;

    if (object_name != MACH_PORT_NULL)
        CALL(&mach_port_deallocate, mach_task_self(), object_name);

    if (address < region_address || address >= region_address + region_size)
        return false;

    if (!(info.protection & VM_PROT_READ))
        return false;

    if (info.protection & VM_PROT_NONE)
        return false;

    return true;
}

uintptr_t GetProperty(lua_State *L, uintptr_t Instance, bool Raw)
{
    if (lua_userdatatag(L, 1) != InstanceTag)
        luaL_error(L, "%s", OBF("invalid instance"));

    // int AtomString;
    // lua_tostringatom(L, 2, &AtomString);
    // uintptr_t KTable = ((uintptr_t *)Offsets::KTable_)[AtomString];
    // if (!KTable)
    // 	luaL_error(L, "%s", OBF("property does not exist"));
    size_t size;
    const char *str = lua_tolstring(L, 2, &size);
    std::string string(str, size);
    uintptr_t Prop = Offsets::GetProperty(str);
    if (!Prop)
        luaL_error(L, "%s", OBF("property does not exist"));
    // clang-format off
	const uintptr_t Property = Offsets::PropertyList(*(uintptr_t *)(Instance + Offsets::ClassDescriptor) + Offsets::PropertyDescriptor, &Prop);
    // clang-format on

    if (!Property)
        luaL_error(L, "%s", OBF("property does not exist"));

    if (Raw)
    {
        return Property;
    }
    else
    {
        return *(uintptr_t *)Property;
        /*
         v4 = *(_QWORD *)(a1 + 24);
  v23[0] = *(_QWORD *)(a2 + 8);
  v5 = sub_1009704D0(v4 + 0x2C0, v23);
  if ( !v5 || *(_DWORD *)(v5 + 8) )
    return 0;
  v8 = *(_QWORD *)v5;
  if ( (*(_BYTE *)(*(_QWORD *)v5 + 135LL) & 0x10) == 0 )
  {
    v20 = *(_QWORD *)(v8 + 8);
    if ( *(char *)(v20 + 23) < 0 )
      v20 = *(_QWORD *)v20;
    v23[0] = v20;
    sub_1009C3AB4("Unable to query property {}. It is not scriptable", v23);
    __int64 __fastcall sub_1014869B4(__int64 a1, const char *a2, __int64 a3, __int64 a4)
{
  const char *v6; // x22
  __int64 v8; // x8
  __int64 result; // x0
  __int64 v10; // x22
  __int64 v11; // x21
  __int64 **v12; // x2
  __int64 (__fastcall *v13)(); // x1
  std::__shared_weak_count *v14; // x8
  __int64 v15; // x0
  __int64 v16; // x1
  __int64 v17; // x8
  const char *v18; // x8
  __int64 v19; // [xsp+10h] [xbp-40h] BYREF
  std::__shared_weak_count *v20; // [xsp+18h] [xbp-38h]
  _QWORD v21[2]; // [xsp+20h] [xbp-30h] BYREF

  v6 = a2;
  v8 = *(_QWORD *)(*(_QWORD *)a1 + 0x18LL);
  v21[0] = a2;
  result = sub_1009704D0(v8 + 0x2C0);
  if ( result )
  {
    switch ( *(_DWORD *)(result + 8) )
    {
      case 0:
        v10 = *(_QWORD *)result;
        if ( (*(_BYTE *)(*(_QWORD *)result + 0x87LL) & 0x10) == 0 )
          goto LABEL_4;
        sub_10148F80C(a4, v10);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 0xA1) )
          sub_10148F884(a4, v10);
        v17 = *(_QWORD *)a1;
        v21[0] = v10;
        v21[1] = v17;
        sub_10148F904(v21, a4, a3);
        if ( byte_1055D6570 )
          ++*(_QWORD *)(v10 + 64);
        v15 = a4;
        v16 = v10;
        goto LABEL_31;
      case 1:
        v11 = *(_QWORD *)result;
        sub_1014908F4(a4, *(_QWORD *)result);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 161) )
          sub_101490960(a4, v11);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 162) )
          sub_1014909E0(v11);
        v14 = *(std::__shared_weak_count **)(a1 + 8);
        v19 = *(_QWORD *)a1;
        v20 = v14;
        if ( v14 )
          atomic_fetch_add_explicit(&v14->__shared_weak_owners_, 1u, memory_order_relaxed);
        sub_101490A64(&v19, v11, a4);
        if ( v20 )
          std::__shared_weak_count::__release_weak(v20);
        goto LABEL_30;
      case 2:
        v11 = *(_QWORD *)result;
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 161) )
          sub_101484BF0(a4, v11);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 162) )
          sub_101484C70(v11);
        sub_101484A00(a4, *(_QWORD *)a1, v11);
        sub_1031336B4(a4, v11, 0);
        sub_103133990(a4, 4294957295LL);
        if ( (unsigned int)sub_103132508(a4, -1) )
          goto LABEL_30;
        sub_1031321B0(a4, 4294967294LL);
        sub_1031336B4(a4, v11, 0);
        v12 = *(__int64 ***)(v11 + 8);
        if ( *((char *)v12 + 23) < 0 )
          v12 = (__int64 **)*v12;
        v13 = sub_1014845CC;
        goto LABEL_21;
      case 3:
        v11 = *(_QWORD *)result;
        sub_101484A00(a4, *(_QWORD *)a1, *(_QWORD *)result);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 161) )
          sub_101484BF0(a4, v11);
        if ( *(_BYTE *)(sub_100FB20E0(a4) + 162) )
          sub_101484C70(v11);
        sub_1031336B4(a4, v11, 0);
        sub_103133990(a4, 4294957295LL);
        if ( (unsigned int)sub_103132508(a4, -1) )
          goto LABEL_30;
        sub_1031321B0(a4, 4294967294LL);
        sub_1031336B4(a4, v11, 0);
        v12 = *(__int64 ***)(v11 + 8);
        if ( *((char *)v12 + 23) < 0 )
          v12 = (__int64 **)*v12;
        v13 = sub_101484D00;
LABEL_21:
        sub_103133578(a4, v13, v12, 1, 0);
        sub_1031336B4(a4, v11, 0);
        sub_10313246C(a4, -2);
        sub_103133F44(a4, 4294957295LL);
LABEL_30:
        v15 = a4;
        v16 = v11;
LABEL_31:
        sub_1014EC1C4(v15, v16, 0);
        result = 1;
        break;
      case 4:
        if ( v6[23] < 0 )
          v6 = *(const char **)v6;
        v18 = *(const char **)(*(_QWORD *)(*(_QWORD *)a1 + 24LL) + 8LL);
        if ( v18[23] < 0 )
          v18 = *(const char **)v18;
        sub_103E11078(
          "%s is a callback member of %s; you can only set the callback value, get is not available",
          v6,
          v18);
      default:
LABEL_4:
        result = 0;
        break;
    }
  }
  return result;
}*/
    }
}

int libsize(const luaL_Reg *l)
{
    int size = 0;
    for (; l->name; l++)
        size++;
    return size;
}

void OverrideLib(lua_State *L, const char *name, const luaL_Reg *l)
{
    lua_getglobal(L, name);
    lua_newtable(L);
    lua_insert(L, -2);

    lua_pushnil(L);
    while (lua_next(L, -2))
    {
        const char *key = lua_tostring(L, -2);
        lua_setfield(L, -4, key);
    }

    lua_pop(L, 1);
    for (; l->name; l++)
    {
        lua_pushcfunction(L, l->func, l->name);
        lua_setfield(L, -2, l->name);
    }

    lua_setglobal(L, name);
}

std::string GenerateRandomString(int length)
{
    const char *charset = OBF("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");
    size_t CharsetLen = strlen(charset);

    std::string result;
    for (int i = 0; i < length; ++i)
        result += charset[CALL(&rand) % CharsetLen];
    return result;
}

std::string GetHWID()
{
    if (!SpoofedHWID.empty())
        return SpoofedHWID;

    uuid_t uuid;
    struct timespec timeout = {0, 0};
    if (CALL(&gethostuuid, (unsigned char *)uuid, &timeout) != 0)
        return OBF("Error");

    std::array<char, 37> string;
    CALL(&uuid_unparse, uuid, string.data());
    std::string uuidstr = std::string(string.data());

    unsigned char hash[SHA384_DIGEST_LENGTH];
    unsigned int hashlen = 0;
    if (CALL(&EVP_Digest, uuidstr.c_str(), uuidstr.size(), hash, &hashlen, CALL(&EVP_sha384), nullptr) != 1 || hashlen != SHA384_DIGEST_LENGTH)
        return OBF("Error");

    std::stringstream ss;
    for (int i = 0; i < SHA384_DIGEST_LENGTH; ++i)
    {
        ss << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
    }

    return ss.str();
}

struct CurlHandle
{
    CURL *handle;

    CurlHandle()
        : handle(CALL(&curl_easy_init))
    {
    }

    operator bool() const { return handle != nullptr; }
    operator CURL *() const { return handle; }

    ~CurlHandle()
    {
        if (handle)
            CALL(&curl_easy_cleanup, handle);
    }

    CurlHandle(const CurlHandle &) = delete;
    CurlHandle &operator=(const CurlHandle &) = delete;
};

struct CurlSlist
{
    curl_slist *list;

    CurlSlist() : list(nullptr) {}

    void append(const std::string &str)
    {
        list = CALL(&curl_slist_append, list, str.c_str());
    }

    curl_slist *get() const { return list; }

    ~CurlSlist()
    {
        if (list)
            CALL(&curl_slist_free_all, list);
    }

    CurlSlist(const CurlSlist &) = delete;
    CurlSlist &operator=(const CurlSlist &) = delete;
};

size_t WriteCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    std::string *Response = static_cast<std::string *>(userdata);
    size_t Total = size * nmemb;
    Response->append(ptr, Total);
    return Total;
}

Structures::WebResponse RequestC(const std::string &Url, std::string Method, const std::string &Body, const std::unordered_map<std::string, std::string> &RequestHeaders, const std::unordered_map<std::string, std::string> &Cookies, long TimeoutMs = 0)
{
    Structures::WebResponse Response;
    CurlHandle Curl;

    if (!Curl)
    {
        Response.Success = false;
        Response.ResponseBody = OBF("could not initiate curl");
        return Response;
    }

    CurlSlist Headers;
    std::vector<std::string> HeaderStorage;
    std::string HWID = GetHWID();

    if (HWID.empty())
    {
        Response.Success = false;
        Response.ResponseBody = OBF("could not get HWID");
        return Response;
    }

    CALL(&curl_easy_setopt, Curl, CURLOPT_URL, Url.c_str());
    CALL(&curl_easy_setopt, Curl, CURLOPT_PROTOCOLS_STR, OBF("http,https,ws,wss,ftp,ftps"));
    CALL(&curl_easy_setopt, Curl, CURLOPT_REDIR_PROTOCOLS_STR, OBF("http,https,ws,wss,ftp,ftps"));
    CALL(&curl_easy_setopt, Curl, CURLOPT_FOLLOWLOCATION, 1L);
    CALL(&curl_easy_setopt, Curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    CALL(&curl_easy_setopt, Curl, CURLOPT_WRITEDATA, &Response.ResponseBody);
    if (TimeoutMs > 0)
        CALL(&curl_easy_setopt, Curl, CURLOPT_TIMEOUT_MS, TimeoutMs);

    std::string RawHeaders;
    CALL(&curl_easy_setopt, Curl, CURLOPT_HEADERFUNCTION, WriteCallback);
    CALL(&curl_easy_setopt, Curl, CURLOPT_HEADERDATA, &RawHeaders);

    auto MethodUpper = Method;
    std::transform(MethodUpper.begin(), MethodUpper.end(), MethodUpper.begin(), ::toupper);

    auto SetRequestBody = [&]()
    {
        CALL(&curl_easy_setopt, Curl, CURLOPT_POSTFIELDS, Body.data());
        CALL(&curl_easy_setopt, Curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(Body.size()));
    };

    if (MethodUpper == OBF("GET"))
    {
        CALL(&curl_easy_setopt, Curl, CURLOPT_HTTPGET, 1L);
    }
    else if (MethodUpper == OBF("POST"))
    {
        CALL(&curl_easy_setopt, Curl, CURLOPT_POST, 1L);
        SetRequestBody();
    }
    else if (MethodUpper == OBF("HEAD"))
    {
        CALL(&curl_easy_setopt, Curl, CURLOPT_NOBODY, 1L);
    }
    else
    {
        CALL(&curl_easy_setopt, Curl, CURLOPT_CUSTOMREQUEST, Method.c_str());
        if (!Body.empty())
        {
            SetRequestBody();
        }
    }

    HeaderStorage.reserve(3 + RequestHeaders.size());
    auto AddHeader = [&](const std::string &h)
    {
        HeaderStorage.push_back(h);
        Headers.append(HeaderStorage.back());
    };

    auto IsUserAgentKey = [](const std::string &Key)
    {
        if (Key.size() != 10)
            return false;

        static const std::string Needle = OBF("user-agent");
        for (size_t i = 0; i < 10; ++i)
        {
            const unsigned char c = static_cast<unsigned char>(Key[i]);
            if (std::tolower(c) != Needle[i])
                return false;
        }
        return true;
    };

    std::string UserAgent = OBF("Roblox/WinInet");
    for (const auto &[Key, Value] : RequestHeaders)
    {
        if (IsUserAgentKey(Key))
        {
            UserAgent = Value;
            break;
        }
    }

    CALL(&curl_easy_setopt, Curl, CURLOPT_USERAGENT, UserAgent.c_str());
    AddHeader(OBF("Opiumware-Fingerprint: ") + HWID);
    AddHeader(OBF("Opiumware-User-Identifier: ") + HWID);

    for (const auto &[Key, Value] : RequestHeaders)
    {
        if (IsUserAgentKey(Key))
            continue;

        AddHeader(Key + OBF(": ") + Value);
    }

    CALL(&curl_easy_setopt, Curl, CURLOPT_HTTPHEADER, Headers.get());

    if (!Cookies.empty())
    {
        std::string CookieStr;
        CookieStr.reserve(Cookies.size() * 32);
        for (const auto &[Key, Value] : Cookies)
            CookieStr += Key + OBF("=") + Value + OBF("; ");
        CALL(&curl_easy_setopt, Curl, CURLOPT_COOKIE, CookieStr.c_str());
    }

    CURLcode Res = CALL(&curl_easy_perform, Curl);
    if (Res != CURLE_OK)
    {
        Response.Success = false;
        Response.ResponseBody = CALL(&curl_easy_strerror, Res);
        return Response;
    }

    CALL(&curl_easy_getinfo, Curl, CURLINFO_RESPONSE_CODE, &Response.StatusCode);

    size_t Start = 0;
    while (true)
    {
        size_t End = RawHeaders.find("\r\n", Start);
        if (End == std::string::npos)
            break;

        std::string_view Line = std::string_view(RawHeaders).substr(Start, End - Start);
        Start = End + 2;

        size_t Sep = Line.find(": ");
        if (Sep != std::string::npos)
        {
            Response.Headers[std::string(Line.substr(0, Sep))] = std::string(Line.substr(Sep + 2));
        }
    }

    Response.Success = true;
    Response.ResponseSuccess = (Response.StatusCode >= 200 && Response.StatusCode < 300);
    return Response;
}

std::string HttpGetC(lua_State *L, const std::string &Url)
{
    Structures::WebResponse Response = RequestC(Url, OBF("GET"), "", {}, {});
    if (!Response.Success)
    {
        Offsets::Print(2, OBF("HTTP Exception while yielding: %s"), Response.ResponseBody.c_str());
        return std::string{};
    }
    return Response.ResponseBody;
}

uintptr_t GetTaskScheduler()
{
    // unsigned int res = Offsets::UseFirstScheduler();
    // if (res)
    // {
        return Offsets::TaskScheduler;
    // }
    // else
    // {
        // return Offsets::TaskScheduler2;
    // }
}
std::vector<std::weak_ptr<uintptr_t>> GetInstances(lua_State* L) // ts not a weak ptr btw
{
    std::vector<std::weak_ptr<uintptr_t>> Instances;

    lua_pushlightuserdata(L, (void*)(Offsets::PushInstance_));
    lua_rawget(L, LUA_REGISTRYINDEX);
    if (!lua_istable(L, -1))
    {
        lua_pop(L, 1);
        return Instances;
    }

    lua_pushnil(L);
    while (lua_next(L, -2))
    {
        void *ptr = lua_touserdata(L, -1);
        if (ptr)
        {
            std::weak_ptr<uintptr_t> Instance = *(std::weak_ptr<uintptr_t> *)(*(uintptr_t *)ptr + 8);
            if (Instance.expired())
            {
                lua_pop(L, 1);
                continue;
            }

            auto Inst = Instance.lock();
			if (!Inst)
            {
                lua_pop(L, 1);
				continue;
            }
            
			auto RawInst = Inst.get();
			if (!RawInst || !IsValidPointer(RawInst))
            {
                lua_pop(L, 1);
				continue;
            }         
            
            if (!inline_strcmp(luaL_typename(L, -1), OBF("Instance")))
                Instances.emplace_back(Inst);
        }

        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    return Instances;
}

const char *GetSSOString(uintptr_t str, size_t *len)
{
    uint64_t meta = *(uint64_t *)str;

    if (meta & 1) // heap string
    {
        *len = *(uint64_t *)(str + 8);
        return *(const char **)(str + 16);
    }
    else // inline string
    {
        *len = meta >> 1;
        return (const char *)(str + 1);
    }
}

const char *GetClassName(uintptr_t Instance)
{
    uintptr_t ClassName = *(uintptr_t *)(*(uintptr_t *)(Instance + Offsets::ClassDescriptor) + Offsets::ClassName);
#ifdef ARM64V
    const char *name = (const char *)ClassName;
#else
    size_t len;
    const char *name = GetSSOString(ClassName, &len);
#endif
    return name;
}

std::string encodeb64(const std::string &input)
{
    BIO *B64 = CALL(&BIO_new, BIO_f_base64());
    BIO *Mem = CALL(&BIO_new, BIO_s_mem());
    CALL(&BIO_push, B64, Mem);
    CALL(&BIO_set_flags, B64, BIO_FLAGS_BASE64_NO_NL);

    CALL(&BIO_write, B64, input.data(), input.size());
    BIO_flush(B64);

    BUF_MEM *memory;
    BIO_get_mem_ptr(B64, &memory);
    std::string Result(memory->data, memory->length);

    CALL(&BIO_free_all, B64);
    return Result;
}

bool Active()
{
    return Frontmost(OBF("Roblox"));
}
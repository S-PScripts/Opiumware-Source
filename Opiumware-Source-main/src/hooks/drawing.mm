#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <initializer_list>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#import "dependencies/imgui/imgui.h"
#import "dependencies/imgui/backends/imgui_impl_metal.h"
#include "../environment/drawing/drawing.hpp"
#include "../environment/drawing/fonts.hpp"

extern std::atomic<uintptr_t> DataModel;
bool Frontmost(const char* Name)
{
    if (!Name)
        return false;

    @autoreleasepool
    {
        NSRunningApplication* FrontmostApplication = [[NSWorkspace sharedWorkspace] frontmostApplication];
        NSString* FrontmostName = FrontmostApplication.localizedName;
        if (!FrontmostName)
            return false;

        NSString* ExpectedName = [NSString stringWithUTF8String:Name];
        if (!ExpectedName)
            return false;

        return [FrontmostName caseInsensitiveCompare:ExpectedName] == NSOrderedSame;
    }
}

namespace Offsets
{
    extern uintptr_t Workspace;
}

static id<CAMetalDrawable> my_nextDrawable(id Self, SEL Cmd);
static void CommitHook(id Self, SEL Cmd);
static void RefreshHooks(const char* Reason);
static bool RenderDrawingImage(const Drawing::DrawingObject& Object, ImDrawList* DrawList, ImU32 Color);
static bool IsInActiveGameSession();
static ImFont* ResolveDrawingFont(int FontType);
static void SetupDrawingFonts();

struct HookEntry
{
    Class cls;
    SEL sel;
    IMP OriginalImp;
};

static std::vector<HookEntry> Hooks;

static ImGuiContext* ImguiContext = nullptr;
static bool MetalBackendInit = false;
static bool ImageCallback = false;
static std::mutex ImGuiFrameMutex;

static int CommitCallCount = 0;
static int RescanCount = 0;
static thread_local id<CAMetalDrawable> PendingDrawable = nil;
static id<MTLDevice> CurrentRenderDevice = nil;
static uint64_t FrameCounter = 0;
static ImFont* DrawingFonts[4] = {nullptr, nullptr, nullptr, nullptr};

struct ImageCacheEntry
{
    id<MTLTexture> Texture = nil;
    uint64_t LastUsedFrame = 0;
};

static std::unordered_map<size_t, ImageCacheEntry> ImageCache;

static void StorePendingDrawable(id<CAMetalDrawable> Drawable)
{
    if (PendingDrawable == Drawable)
        return;

    if (PendingDrawable)
        [PendingDrawable release];

    PendingDrawable = Drawable ? [Drawable retain] : nil;
}

static id<CAMetalDrawable> TakePendingDrawable()
{
    id<CAMetalDrawable> Drawable = PendingDrawable;
    PendingDrawable = nil;
    return Drawable;
}

static id<MTLTexture> CreateTextureFromBytes(id<MTLDevice> Device, const std::string& Bytes)
{
    if (!Device || Bytes.empty())
        return nil;

    NSData* Data = [NSData dataWithBytes:Bytes.data() length:Bytes.size()];
    if (!Data)
        return nil;

    NSImage* Image = [[NSImage alloc] initWithData:Data];
    if (!Image)
        return nil;

    NSRect Rect = NSMakeRect(0, 0, Image.size.width, Image.size.height);
    CGImageRef CgImage = [Image CGImageForProposedRect:&Rect context:nil hints:nil];
    if (!CgImage)
        return nil;

    const size_t Width = CGImageGetWidth(CgImage);
    const size_t Height = CGImageGetHeight(CgImage);
    if (Width == 0 || Height == 0)
        return nil;

    const size_t BytesPerRow = Width * 4;
    std::vector<unsigned char> Rgba(BytesPerRow * Height);

    CGColorSpaceRef ColorSpace = CGColorSpaceCreateDeviceRGB();
    if (!ColorSpace)
        return nil;

    CGContextRef Context = CGBitmapContextCreate(
        Rgba.data(),
        Width,
        Height,
        8,
        BytesPerRow,
        ColorSpace,
        (CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big
    );
    CGColorSpaceRelease(ColorSpace);
    if (!Context)
        return nil;

    CGContextTranslateCTM(Context, 0.0, (CGFloat)Height);
    CGContextScaleCTM(Context, 1.0, -1.0);
    CGContextDrawImage(Context, CGRectMake(0.0, 0.0, (CGFloat)Width, (CGFloat)Height), CgImage);
    CGContextRelease(Context);

    MTLTextureDescriptor* Descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:Width height:Height mipmapped:NO];
    Descriptor.usage = MTLTextureUsageShaderRead;

    id<MTLTexture> Texture = [Device newTextureWithDescriptor:Descriptor];
    if (!Texture)
        return nil;

    [Texture replaceRegion:MTLRegionMake2D(0, 0, Width, Height) mipmapLevel:0 withBytes:Rgba.data() bytesPerRow:BytesPerRow];
    return Texture;
}

static void PruneImageCache()
{
    uint64_t KMaxUnusedFrames = 1200;
    for (auto It = ImageCache.begin(); It != ImageCache.end();)
    {
        if (FrameCounter - It->second.LastUsedFrame > KMaxUnusedFrames)
            It = ImageCache.erase(It);
        else
            ++It;
    }

    size_t KMaxCachedImages = 128;
    if (ImageCache.size() <= KMaxCachedImages)
        return;

    std::vector<std::pair<size_t, uint64_t>> Ages;
    Ages.reserve(ImageCache.size());
    for (const auto& Pair : ImageCache)
        Ages.push_back({Pair.first, Pair.second.LastUsedFrame});

    std::sort(Ages.begin(), Ages.end(), [](const auto& Left, const auto& Right)
    {
        return Left.second < Right.second;
    });

    const size_t RemoveCount = ImageCache.size() - KMaxCachedImages;
    for (size_t I = 0; I < RemoveCount; ++I)
        ImageCache.erase(Ages[I].first);
}

static bool RenderDrawingImage(const Drawing::DrawingObject& Object, ImDrawList* DrawList, ImU32 Color)
{
    if (!DrawList || !CurrentRenderDevice || Object.Image.Data.empty())
        return false;

    const size_t Key = std::hash<std::string>{}(Object.Image.Data);
    id<MTLTexture> Texture = nil;

    auto Iter = ImageCache.find(Key);
    if (Iter != ImageCache.end() && Iter->second.Texture)
    {
        Iter->second.LastUsedFrame = FrameCounter;
        Texture = Iter->second.Texture;
    }
    else
    {
        Texture = CreateTextureFromBytes(CurrentRenderDevice, Object.Image.Data);
        if (!Texture)
            return false;

        ImageCache[Key] = ImageCacheEntry{Texture, FrameCounter};
    }

    const ImVec2 MinPos = Object.Image.Position;
    const ImVec2 MaxPos = ImVec2(Object.Image.Position.x + Object.Image.Size.x, Object.Image.Position.y + Object.Image.Size.y);
    const ImTextureRef TextureRef((ImTextureID)(uintptr_t)Texture);
    const ImVec2 Uv0(0.0f, 1.0f);
    const ImVec2 Uv1(1.0f, 0.0f);

    if (Object.Image.Rounding > 0.0f)
    {
        DrawList->AddImageRounded(TextureRef, MinPos, MaxPos, Uv0, Uv1, Color, Object.Image.Rounding, ImDrawFlags_RoundCornersAll);
    }
    else
    {
        DrawList->AddImage(TextureRef, MinPos, MaxPos, Uv0, Uv1, Color);
    }

    return true;
}

static bool IsInActiveGameSession()
{
    const uintptr_t CurrentDataModel = DataModel.load();
    if (!CurrentDataModel)
        return false;
    return *(uintptr_t *)(CurrentDataModel + Offsets::Workspace) != 0;
}

static ImFont* AddMemoryFont(ImFontAtlas* Atlas, const unsigned char* Data, unsigned int Length, float Size)
{
    if (!Atlas || !Data || Length == 0)
        return nullptr;

    ImFontConfig Config;
    Config.FontDataOwnedByAtlas = false;
    Config.OversampleH = 1;
    Config.OversampleV = 1;
    Config.PixelSnapH = true;
    return Atlas->AddFontFromMemoryTTF((void*)Data, (int)Length, Size, &Config);
}

static ImFont* ResolveDrawingFont(int FontType)
{
    if (FontType < 0 || FontType > 3)
        return DrawingFonts[0];

    ImFont* Selected = DrawingFonts[FontType];
    return Selected ? Selected : DrawingFonts[0];
}

static void SetupDrawingFonts()
{
    ImGuiIO& Io = ImGui::GetIO();
    Io.Fonts->Clear();

    ImFont* System = AddMemoryFont(Io.Fonts, SystemFontData, SystemFontLength, 16.0f);
    ImFont* Plex = AddMemoryFont(Io.Fonts, PlexFontData, PlexFontLength, 16.0f);
    ImFont* Mono = AddMemoryFont(Io.Fonts, MonoSpaceData, MonoSpaceLength, 16.0f);
    ImFont* UI = System;

    ImFont* Fallback = Io.Fonts->AddFontDefault();
    if (!UI)
        UI = Fallback;
    if (!System)
        System = UI;
    if (!Plex)
        Plex = UI;
    if (!Mono)
        Mono = UI;

    Io.FontDefault = UI;
    DrawingFonts[0] = UI;
    DrawingFonts[1] = System;
    DrawingFonts[2] = Plex;
    DrawingFonts[3] = Mono;
}

static float GetMainDisplayScale()
{
    CGDirectDisplayID DisplayId = CGMainDisplayID();
    CGRect Bounds = CGDisplayBounds(DisplayId);
    if (Bounds.size.width <= 0.0)
        return 1.0f;

    CGDisplayModeRef Mode = CGDisplayCopyDisplayMode(DisplayId);
    if (!Mode)
        return 1.0f;

    float Scale = (float)CGDisplayModeGetPixelWidth(Mode) / (float)Bounds.size.width;
    CFRelease(Mode);
    return (Scale > 0.0f) ? Scale : 1.0f;
}

static void FeedFallbackMouseInput(ImGuiIO& Io)
{
    Io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);

    NSWindow* Window = NSApp.keyWindow ?: NSApp.mainWindow;
    NSView* View = Window.contentView;

    if (Window && View)
    {
        NSPoint MousePoint = [NSEvent mouseLocation];
        MousePoint = [Window convertPointFromScreen:MousePoint];
        MousePoint = [View convertPoint:MousePoint fromView:nil];
        if (![View isFlipped])
            MousePoint = NSMakePoint(MousePoint.x, View.bounds.size.height - MousePoint.y);

        Io.AddMousePosEvent((float)MousePoint.x, (float)MousePoint.y);
    }

    NSUInteger PressedButtons = [NSEvent pressedMouseButtons];
    Io.AddMouseButtonEvent(0, (PressedButtons & (1u << 0)) != 0);
    Io.AddMouseButtonEvent(1, (PressedButtons & (1u << 1)) != 0);
    Io.AddMouseButtonEvent(2, (PressedButtons & (1u << 2)) != 0);
}


static IMP FindOriginalImp(id Self, SEL sel)
{
    Class InstanceClass = object_getClass(Self);
    for (const HookEntry& Entry : Hooks)
    {
        if (Entry.sel != sel)
            continue;
        if (InstanceClass == Entry.cls || [Self isKindOfClass:Entry.cls])
            return Entry.OriginalImp;
    }
    return nullptr;
}

static id<CAMetalDrawable> CallOriginalNextDrawable(id Self, SEL Cmd)
{
    IMP OriginalImp = FindOriginalImp(Self, Cmd);
    if (OriginalImp)
        return ((id<CAMetalDrawable> (*)(id, SEL))OriginalImp)(Self, Cmd);
    return nil;
}

static void CallOriginalCommit(id Self, SEL Cmd)
{
    IMP OriginalImp = FindOriginalImp(Self, Cmd);
    if (OriginalImp)
        ((void (*)(id, SEL))OriginalImp)(Self, Cmd);
}

static bool RenderOverlayOnCommandBuffer(id<MTLCommandBuffer> CommandBuffer, id<CAMetalDrawable> Drawable)
{
    std::unique_lock<std::mutex> FrameLock(ImGuiFrameMutex, std::try_to_lock);
    if (!FrameLock.owns_lock())
        return false;

    if (!CommandBuffer || !Drawable || !Drawable.texture)
        return false;

    id<MTLDevice> Device = Drawable.texture.device;
    if (!Device)
        return false;

    if (!ImguiContext)
    {
        IMGUI_CHECKVERSION();
        ImguiContext = ImGui::CreateContext();
        ImGui::StyleColorsDark();
        SetupDrawingFonts();
        Drawing::SetFontResolveCallback(ResolveDrawingFont);
    }

    ImGui::SetCurrentContext(ImguiContext);
    if (!MetalBackendInit)
        MetalBackendInit = ImGui_ImplMetal_Init(Device);
    if (!MetalBackendInit)
        return false;

    if (!ImageCallback)
    {
        Drawing::SetImageRenderCallback(RenderDrawingImage);
        ImageCallback = true;
    }

    CurrentRenderDevice = Device;
    FrameCounter++;
    PruneImageCache();
    const bool InGameSession = IsInActiveGameSession();
    if (!InGameSession)
        ImageCache.clear();
    Drawing::NotifyGameState(InGameSession);

    ImGuiIO& Io = ImGui::GetIO();
    NSWindow* Window = NSApp.keyWindow ?: NSApp.mainWindow;
    NSView* View = Window.contentView;
    if (Window && View)
    {
        float FbScale = (float)Window.backingScaleFactor;
        Io.DisplaySize = ImVec2((float)View.bounds.size.width, (float)View.bounds.size.height);
        Io.DisplayFramebufferScale = ImVec2(FbScale, FbScale);
    }
    else
    {
        float DisplayScale = GetMainDisplayScale();
        Io.DisplayFramebufferScale = ImVec2(DisplayScale, DisplayScale);
        Io.DisplaySize = ImVec2((float)Drawable.texture.width / DisplayScale, (float)Drawable.texture.height / DisplayScale);
    }

    static CFAbsoluteTime SLastTime = 0.0;
    CFAbsoluteTime Now = CFAbsoluteTimeGetCurrent();
    Io.DeltaTime = (SLastTime > 0.0) ? (float)(Now - SLastTime) : (1.0f / 60.0f);
    if (Io.DeltaTime <= 0.0f)
        Io.DeltaTime = 1.0f / 60.0f;
    SLastTime = Now;

    FeedFallbackMouseInput(Io);

    if (!Io.Fonts->IsBuilt())
        ImGui_ImplMetal_CreateDeviceObjects(Device);

    MTLRenderPassDescriptor* Pass = [MTLRenderPassDescriptor renderPassDescriptor];
    Pass.colorAttachments[0].texture = Drawable.texture;
    Pass.colorAttachments[0].loadAction = MTLLoadActionLoad;
    Pass.colorAttachments[0].storeAction = MTLStoreActionStore;

    ImGui_ImplMetal_NewFrame(Pass);
    ImGui::NewFrame();

    Drawing::RenderAll();

    ImGui::Render();
    id<MTLRenderCommandEncoder> Encoder = [CommandBuffer renderCommandEncoderWithDescriptor:Pass];
    if (!Encoder)
        return false;
    ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), CommandBuffer, Encoder);
    [Encoder endEncoding];

    // printf("[drawing] drawing render path active via commit\n");
    return true;
}

static bool InstallHookForClass(Class cls, SEL sel, IMP replacement)
{
    Method OriginalMethod = class_getInstanceMethod(cls, sel);
    if (!OriginalMethod)
        return false;

    IMP OriginalImp = method_getImplementation(OriginalMethod);
    if (OriginalImp == replacement)
        return false;

    const char* types = method_getTypeEncoding(OriginalMethod);
    if (!types)
        return false;

    if (class_addMethod(cls, sel, replacement, types))
    {
        // Method was inherited and is now overridden on this class
        // printf("cls %s has method %s overridden\n", class_getName(cls), sel_getName(sel));
    }
    else
    {
        class_replaceMethod(cls, sel, replacement, types);
    }

    for (HookEntry& Entry : Hooks)
    {
        if (Entry.cls == cls && Entry.sel == sel)
        {
            Entry.OriginalImp = OriginalImp;
            return false;
        }
    }

    Hooks.push_back({ cls, sel, OriginalImp });
    // printf("[drawing] hooked %s on %s\n", sel_getName(sel), class_getName(cls));
    return true;
}

static id<CAMetalDrawable> my_nextDrawable(id Self, SEL Cmd)
{
    id<CAMetalDrawable> Drawable = CallOriginalNextDrawable(Self, Cmd);
    // static bool logged = false;
    // if (drawable && !logged)
    // {
        // printf("[drawing] CAMetalLayer nextDrawable active\n");
    //     logged = true;
    // }

    StorePendingDrawable(Drawable);

    if (Drawable && CommitCallCount == 0 && RescanCount < 3)
    {
        RescanCount++;
        RefreshHooks("nextDrawable");
    }

    return Drawable;
}

static void CommitHook(id Self, SEL Cmd)
{
    CommitCallCount++;
    // if (CommitCallCount <= 3)
        // printf("[drawing] commit path hit (%d)\n", CommitCallCount);

    const bool InGameSession = IsInActiveGameSession();
    if (!InGameSession)
        ImageCache.clear();
    Drawing::NotifyGameState(InGameSession);

    id<CAMetalDrawable> Drawable = TakePendingDrawable();
    if (Drawable)
    {
        id<MTLCommandBuffer> CommandBuffer = (id<MTLCommandBuffer>)Self;
        if (CommandBuffer.device == Drawable.texture.device)
            RenderOverlayOnCommandBuffer(CommandBuffer, Drawable);
        [Drawable release];
    }

    CallOriginalCommit(Self, Cmd);
}

static void RefreshHooks(const char* Reason)
{
    int ClassCount = objc_getClassList(nullptr, 0);
    if (ClassCount <= 0)
        return;

    std::vector<Class> Classes(ClassCount);
    objc_getClassList(Classes.data(), ClassCount);

    int NextDrawableCount = 0;
    int CommitHookCount = 0;
    Protocol* CommandBufferProtocol = @protocol(MTLCommandBuffer);

    Class caMetalLayerClass = (Class)objc_getClass(OBF("CAMetalLayer"));

    auto IsSubclassOfClass = [](Class cls, Class target) -> bool
    {
        if (!cls || !target)
            return false;
        for (Class cur = cls; cur; cur = class_getSuperclass(cur))
        {
            if (cur == target)
                return true;
        }
        return false;
    };

    for (Class cls : Classes)
    {
        if (IsSubclassOfClass(cls, caMetalLayerClass))
        {
            if (InstallHookForClass(cls, @selector(nextDrawable), (IMP)my_nextDrawable))
                NextDrawableCount++;
        }
        if (class_conformsToProtocol(cls, CommandBufferProtocol))
        {
            if (InstallHookForClass(cls, @selector(commit), (IMP)CommitHook))
                CommitHookCount++;
        }
    }

    // printf("[drawing] refresh (%s): nextDrawable=%d commit=%d\n", reason, nextDrawableCount, commitHookCount);
}

extern "C" void HookMTKView() // thx
{
    static bool Hooked = false;
    if (Hooked)
        return;

    RefreshHooks("init");
    Hooked = true;
}

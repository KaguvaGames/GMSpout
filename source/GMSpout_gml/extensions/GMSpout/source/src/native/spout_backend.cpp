// GMSpout backend: Spout 2's sender registry, access mutex and frame counter (third_party/spout, the official sources),
// with the picture drawn from / into GameMaker's surfaces by vs_d3d11.
#include "vs_d3d11.h"

#include "SpoutFrameCount.h"
#include "SpoutSenderNames.h"

#include <condition_variable>
#include <cstring>
#include <dxgi.h>
#include <mutex>
#include <set>
#include <thread>

#define GMSPOUT_SPOUT_VERSION "2.007.018"

namespace vs
{
using d3d::ComPtr;
using d3d::gfx;
using d3d::hr_fail;

namespace
{
// Spout names are in the PC's ANSI code page; GameMaker strings are UTF-8
std::string recode(const std::string& s, UINT from, UINT to)
{
    if (s.empty()) return s;
    const int n = MultiByteToWideChar(from, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 0) return s;
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(from, 0, s.c_str(), -1, w.data(), n);
    const int m = WideCharToMultiByte(to, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (m <= 0) return s;
    std::string o(static_cast<size_t>(m), '\0');
    WideCharToMultiByte(to, 0, w.c_str(), -1, o.data(), m, nullptr, nullptr);
    o.resize(static_cast<size_t>(m) - 1);
    return o;
}
std::string to_ansi(const std::string& s) { return recode(s, CP_UTF8, CP_ACP); }
std::string to_utf8(const std::string& s) { return recode(s, CP_ACP, CP_UTF8); }

// This game's senders (ANSI names), for Source::own
std::mutex g_own_m;
std::set<std::string> g_own;
bool is_own(const std::string& ansi)
{
    std::lock_guard<std::mutex> lk(g_own_m);
    return g_own.count(ansi) != 0;
}

// The registry used on the game's thread. It keeps this game's senders alive: their shared memory is in it.
spoutSenderNames& names()
{
    static spoutSenderNames* n = new spoutSenderNames;
    return *n;
}

DXGI_FORMAT dxgi_of(int format)
{
    switch (static_cast<Format>(format))
    {
        case Format::Rgba8: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case Format::Rgba16Float: return DXGI_FORMAT_R16G16B16A16_FLOAT;
        default: return DXGI_FORMAT_B8G8R8A8_UNORM;
    }
}

int format_of(DWORD f)
{
    switch (f)
    {
        case 0:
        case 21:  // D3DFMT_A8R8G8B8 and D3DFMT_X8R8G8B8 of DirectX 9 senders
        case 22:
        case DXGI_FORMAT_B8G8R8A8_UNORM: return static_cast<int>(Format::Bgra8);
        case DXGI_FORMAT_R8G8B8A8_UNORM: return static_cast<int>(Format::Rgba8);
        case DXGI_FORMAT_R16G16B16A16_FLOAT: return static_cast<int>(Format::Rgba16Float);
        default: return static_cast<int>(Format::Other);
    }
}

std::string exe_name(const std::uint8_t (&desc)[256])
{
    const char* text = reinterpret_cast<const char*>(desc);
    std::string p(text, strnlen(text, sizeof desc));
    const size_t slash = p.find_last_of("\\/");
    if (slash != std::string::npos) p.erase(0, slash + 1);
    if (p.size() > 4 && _stricmp(p.c_str() + p.size() - 4, ".exe") == 0) p.resize(p.size() - 4);
    return to_utf8(p);
}

std::vector<Source> list_sources(spoutSenderNames& reg)
{
    std::vector<Source> out;
    std::set<std::string> all;
    if (!reg.GetSenderNames(&all)) return out;
    for (const auto& n : all)
    {
        SharedTextureInfo i{};
        if (!reg.getSharedInfo(n.c_str(), &i)) continue;  // a name left behind by a program that crashed
        Source s;
        s.id = s.name = to_utf8(n);
        s.app = exe_name(i.description);
        s.width = static_cast<int>(i.width);
        s.height = static_cast<int>(i.height);
        s.format = format_of(i.format);
        s.own = is_own(n);
        out.push_back(std::move(s));
    }
    return out;
}

// The watcher: looks at the sender list four times a second while something in the game needs it
class Watcher
{
public:
    void on(bool yes)
    {
        {
            std::lock_guard<std::mutex> lk(m_);
            on_ = yes;
            if (yes && !t_.joinable())
            {
                quit_ = false;
                t_ = std::thread([this] { run(); });
            }
        }
        cv_.notify_all();
    }
    void stop()
    {
        {
            std::lock_guard<std::mutex> lk(m_);
            on_ = false;
            quit_ = true;
        }
        cv_.notify_all();
        if (t_.joinable()) t_.join();
    }

private:
    void run()
    {
        spoutSenderNames reg;  // its own: the class is not thread-safe, the shared memory behind it is
        std::unique_lock<std::mutex> lk(m_);
        while (!quit_)
        {
            if (!on_)
            {
                cv_.wait(lk);
                continue;
            }
            lk.unlock();
            core::sources_changed(list_sources(reg));
            lk.lock();
            if (!quit_) cv_.wait_for(lk, std::chrono::milliseconds(250));
        }
    }
    std::mutex m_;
    std::condition_variable cv_;
    std::thread t_;
    bool on_ = false, quit_ = false;
};
Watcher& watcher()
{
    static Watcher* w = new Watcher;
    return *w;
}

// Spout counts frames only where the user's registry asks for it (SetFrameCount would write it there, for every program).
// GMSpout always counts, for itself: a receiver of a sender that does not count sees every poll as a new frame.
class FrameCount : public spoutFrameCount
{
public:
    FrameCount() { m_bFrameCount = true; }
};

const char* kBusy = "another program holds the shared texture";

// -------------------------------------------------------------------------------------------------------------------
// Sender
// -------------------------------------------------------------------------------------------------------------------
class SpoutSender final : public SenderBackend
{
public:
    ~SpoutSender() override
    {
        if (reg_.empty()) return;
        names().ReleaseSenderName(reg_.c_str());
        std::lock_guard<std::mutex> lk(g_own_m);
        g_own.erase(reg_);
    }

    Result send_target(const SenderSettings& s) override
    {
        ComPtr<ID3D11Texture2D> src;
        D3D11_TEXTURE2D_DESC d{};
        const Result r = gfx().target_texture(src, d);
        if (r.failed()) return r;
        return send(s, src.Get(), static_cast<int>(d.Width), static_cast<int>(d.Height));
    }

    Result send_pixels(const SenderSettings& s, const std::uint8_t* rgba, int width, int height) override
    {
        if (gen_ != gfx().generation()) up_.Reset();
        const Result r = gfx().upload(up_, DXGI_FORMAT_R8G8B8A8_UNORM, width, height, rgba, static_cast<unsigned>(width) * 4);
        if (r.failed()) return r;
        return send(s, up_.Get(), width, height);
    }

    std::string name() override { return to_utf8(reg_); }
    SenderInfo info() override
    {
        SenderInfo i;
        i.width = w_;
        i.height = h_;
        return i;
    }

private:
    Result send(const SenderSettings& s, ID3D11Texture2D* src, int w, int h)
    {
        if (s.width > 0)
        {
            w = s.width;
            h = s.height;
        }
        Result r = share(s, dxgi_of(s.format), w, h);
        if (r.failed()) return r;
        // The same lock as every Spout program; a receiver holds it for one copy at most
        if (!frame_.CheckTextureAccess(shared_.Get())) return Result(Err::GraphicsFailed, kBusy);
        r = gfx().blit(src, rtv_.Get(), w, h, s.alpha);
        if (!r.failed())
        {
            gfx().ctx()->Flush();  // other devices only see finished command lists
            frame_.SetNewFrame();
        }
        frame_.AllowTextureAccess(shared_.Get());
        return r;
    }

    // Makes the shared texture and the sender's entry in Spout's list, or brings them up to date
    Result share(const SenderSettings& s, DXGI_FORMAT f, int w, int h)
    {
        if (shared_ && f == f_ && w == w_ && h == h_ && gen_ == gfx().generation()) return 0;
        rtv_.Reset();
        shared_.Reset();
        const Result r = gfx().make_texture(shared_, f, w, h, D3D11_USAGE_DEFAULT,
                                            D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_SHARED);
        if (r.failed()) return r;
        HRESULT hr = gfx().dev()->CreateRenderTargetView(shared_.Get(), nullptr, &rtv_);
        ComPtr<IDXGIResource> res;
        HANDLE handle = nullptr;
        if (SUCCEEDED(hr)) hr = shared_.As(&res);
        if (SUCCEEDED(hr)) hr = res->GetSharedHandle(&handle);
        if (FAILED(hr) || !handle)
        {
            shared_.Reset();
            return hr_fail("Sharing the texture", hr);
        }
        const unsigned uw = static_cast<unsigned>(w), uh = static_cast<unsigned>(h);
        bool ok;
        if (reg_.empty())
        {
            char name[256] = {};
            strncpy_s(name, to_ansi(s.name).c_str(), _TRUNCATE);
            names().CleanSenders();  // names of crashed programs would turn "Game" into "Game_1"
            // locked: the watcher must not see the new name before it is known as this game's
            std::lock_guard<std::mutex> lk(g_own_m);
            ok = names().CreateSender(name, uw, uh, handle, static_cast<DWORD>(f));
            if (ok)
            {
                reg_ = name;  // with a number added when the name was taken
                g_own.insert(reg_);
                frame_.CreateAccessMutex(name);
                frame_.EnableFrameCount(name);
            }
            else names().ReleaseSenderName(name);
        }
        else ok = names().UpdateSender(reg_.c_str(), uw, uh, handle, static_cast<DWORD>(f));
        if (!ok)
        {
            shared_.Reset();
            return Result(Err::RegisterFailed, "Spout could not register the sender \"" + s.name + "\"");
        }
        f_ = f;
        w_ = w;
        h_ = h;
        gen_ = gfx().generation();
        return 0;
    }

    std::string reg_;  // the registered name (ANSI)
    FrameCount frame_;
    ComPtr<ID3D11Texture2D> shared_, up_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    DXGI_FORMAT f_ = DXGI_FORMAT_UNKNOWN;
    int w_ = 0, h_ = 0;
    unsigned gen_ = 0;
};

// -------------------------------------------------------------------------------------------------------------------
// Receiver
// -------------------------------------------------------------------------------------------------------------------

// Some drivers crash on a handle of another graphics card instead of returning an error
HRESULT open_shared(ID3D11Device* dev, HANDLE h, ID3D11Texture2D** out)
{
    __try
    {
        return dev->OpenSharedResource(h, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(out));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return E_FAIL;
    }
}

class SpoutReceiver final : public ReceiverBackend
{
public:
    SpoutReceiver(const Source& src, bool cpu) : name_(to_ansi(src.id)), cpu_(cpu)
    {
        frame_.CreateAccessMutex(name_.c_str());
        frame_.EnableFrameCount(name_.c_str());
    }

    Result poll(Picture& pic) override
    {
        if (!gfx().ready()) return Err::NoGraphics;
        SharedTextureInfo i{};
        if (!names().getSharedInfo(name_.c_str(), &i)) return Err::NotConnected;
        if (i.shareHandle == 0) return Result(Err::Unsupported, "the sender shares through memory, not a texture");
        bool fresh = false;
        if (i.shareHandle != handle_ || gen_ != gfx().generation())
        {
            close();
            handle_ = i.shareHandle;
            gen_ = gfx().generation();
            opened_ = open(UlongToHandle(i.shareHandle));
            fresh = true;
        }
        if (opened_.failed()) return opened_;
        pic.width = static_cast<int>(desc_.Width);
        pic.height = static_cast<int>(desc_.Height);
        pic.format = format_of(static_cast<DWORD>(d3d::typed(desc_.Format)));
        pic.gpu = !other_dev_;
        const bool counted = frame_.GetNewFrame();
        if (!counted && !fresh) return 0;
        if (other_dev_)
        {
            const Result r = fetch();
            if (r.failed()) return r;
        }
        return 1;
    }

    Result draw_target() override { return draw(nullptr, 0, 0); }

    Result read_pixels(std::uint8_t* rgba) override
    {
        const int w = static_cast<int>(desc_.Width), h = static_cast<int>(desc_.Height);
        Result r = gfx().make_texture(rgba_, DXGI_FORMAT_R8G8B8A8_UNORM, w, h, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0);
        if (!r.failed()) r = gfx().make_texture(read_, DXGI_FORMAT_R8G8B8A8_UNORM, w, h, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ);
        if (r.failed()) return r;
        ComPtr<ID3D11RenderTargetView> rtv;
        HRESULT hr = gfx().dev()->CreateRenderTargetView(rgba_.Get(), nullptr, &rtv);
        if (FAILED(hr)) return hr_fail("CreateRenderTargetView", hr);
        r = draw(rtv.Get(), w, h);
        if (r.failed()) return r;
        gfx().ctx()->CopyResource(read_.Get(), rgba_.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        hr = gfx().ctx()->Map(read_.Get(), 0, D3D11_MAP_READ, 0, &m);
        if (FAILED(hr)) return hr_fail("Map", hr);
        const size_t row = static_cast<size_t>(w) * 4;
        for (size_t y = 0; y < static_cast<size_t>(h); ++y)
            std::memcpy(rgba + y * row, static_cast<const std::uint8_t*>(m.pData) + y * m.RowPitch, row);
        gfx().ctx()->Unmap(read_.Get(), 0);
        return 0;
    }

private:
    Result draw(ID3D11RenderTargetView* dst, int w, int h)
    {
        if (!tex_) return Err::NoFrame;
        if (other_dev_) return gfx().blit(up_.Get(), dst, w, h, 0);
        if (!frame_.CheckTextureAccess(tex_.Get())) return Result(Err::GraphicsFailed, kBusy);
        const Result r = gfx().blit(tex_.Get(), dst, w, h, 0);
        gfx().ctx()->Flush();  // the copy must be queued before the sender may write again
        frame_.AllowTextureAccess(tex_.Get());
        return r;
    }

    void close()
    {
        tex_.Reset();
        staging_.Reset();
        up_.Reset();
        rgba_.Reset();
        read_.Reset();
        other_ctx_.Reset();
        other_dev_.Reset();
        handle_ = 0;
    }

    Result open(HANDLE h)
    {
        if (!cpu_)
        {
            if (SUCCEEDED(open_shared(gfx().dev(), h, &tex_)) && tex_)
            {
                tex_->GetDesc(&desc_);
                return 0;
            }
            tex_.Reset();
        }
        // Another graphics card has the texture (or the CPU path was asked for): open it with a device of that card
        ComPtr<IDXGIFactory1> fac;
        HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), &fac);
        if (FAILED(hr)) return hr_fail("CreateDXGIFactory1", hr);
        ComPtr<IDXGIAdapter1> ad;
        for (UINT n = 0; SUCCEEDED(fac->EnumAdapters1(n, ad.ReleaseAndGetAddressOf())); ++n)
        {
            DXGI_ADAPTER_DESC1 d{};
            if (FAILED(ad->GetDesc1(&d)) || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) continue;
            ComPtr<ID3D11Device> dev;
            ComPtr<ID3D11DeviceContext> ctx;
            if (FAILED(D3D11CreateDevice(ad.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                         D3D11_SDK_VERSION, &dev, nullptr, &ctx)))
                continue;
            if (FAILED(open_shared(dev.Get(), h, &tex_)) || !tex_)
            {
                tex_.Reset();
                continue;
            }
            tex_->GetDesc(&desc_);
            D3D11_TEXTURE2D_DESC sd = desc_;
            sd.Format = d3d::typed(desc_.Format);
            sd.Usage = D3D11_USAGE_STAGING;
            sd.BindFlags = 0;
            sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            sd.MiscFlags = 0;
            hr = dev->CreateTexture2D(&sd, nullptr, &staging_);
            if (FAILED(hr))
            {
                tex_.Reset();
                return hr_fail("CreateTexture2D", hr);
            }
            other_dev_ = dev;
            other_ctx_ = ctx;
            return 0;
        }
        return Result(Err::GraphicsFailed, "no graphics card of this PC can open the sender's texture");
    }

    // The CPU path: the sender's card -> memory -> the game's card
    Result fetch()
    {
        if (!frame_.CheckTextureAccess(tex_.Get())) return Result(Err::GraphicsFailed, kBusy);
        other_ctx_->CopyResource(staging_.Get(), tex_.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        const HRESULT hr = other_ctx_->Map(staging_.Get(), 0, D3D11_MAP_READ, 0, &m);
        frame_.AllowTextureAccess(tex_.Get());
        if (FAILED(hr)) return hr_fail("Map", hr);
        const Result r = gfx().upload(up_, d3d::typed(desc_.Format), static_cast<int>(desc_.Width), static_cast<int>(desc_.Height), m.pData, m.RowPitch);
        other_ctx_->Unmap(staging_.Get(), 0);
        return r;
    }

    std::string name_;  // ANSI
    bool cpu_;
    FrameCount frame_;
    std::uint32_t handle_ = 0;
    unsigned gen_ = 0;
    Result opened_;
    D3D11_TEXTURE2D_DESC desc_{};
    ComPtr<ID3D11Texture2D> tex_;           // the sender's texture, on the game's device or on other_dev_
    ComPtr<ID3D11Device> other_dev_;        // set: the CPU path
    ComPtr<ID3D11DeviceContext> other_ctx_;
    ComPtr<ID3D11Texture2D> staging_, up_;  // CPU path: on other_dev_, on the game's device
    ComPtr<ID3D11Texture2D> rgba_, read_;   // read_pixels
};
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// vs::plat
// ---------------------------------------------------------------------------------------------------------------------
namespace plat
{
bool supported() { return true; }
std::string version() { return "Spout " GMSPOUT_SPOUT_VERSION ", Direct3D 11"; }
std::string graphics() { return gfx().ready() ? "Direct3D 11, " + gfx().card() : ""; }

Result set_graphics(double device, double context)
{
    return gfx().set(reinterpret_cast<ID3D11Device*>(static_cast<std::uintptr_t>(device)),
                     reinterpret_cast<ID3D11DeviceContext*>(static_cast<std::uintptr_t>(context)));
}

std::vector<Source> sources() { return list_sources(names()); }  // the game's thread only

void watch(bool on) { watcher().on(on); }

bool default_source(const std::vector<Source>& list, Source& out)
{
    char active[256] = {};
    spoutSenderNames reg;  // also called by the watcher
    if (reg.GetActiveSender(active) && !is_own(active))
    {
        const std::string id = to_utf8(active);
        for (const auto& s : list)
            if (s.id == id)
            {
                out = s;
                return true;
            }
    }
    for (const auto& s : list)
        if (!s.own)
        {
            out = s;
            return true;
        }
    return false;
}

std::unique_ptr<SenderBackend> make_sender(const SenderSettings&, Result& r)
{
    if (!gfx().ready())
    {
        r = Err::NoGraphics;
        return nullptr;
    }
    return std::make_unique<SpoutSender>();
}

std::unique_ptr<ReceiverBackend> make_receiver(const Source& src, const ReceiverOptions& o, Result& r)
{
    if (!gfx().ready())
    {
        r = Err::NoGraphics;
        return nullptr;
    }
    return std::make_unique<SpoutReceiver>(src, o.cpu);
}

void shutdown() { watcher().stop(); }
}  // namespace plat
}  // namespace vs

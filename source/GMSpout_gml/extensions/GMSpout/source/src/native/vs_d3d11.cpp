#include "vs_d3d11.h"
#include "vs_blit.h"

#include <cstdio>
#include <cstring>
#include <dxgi.h>

namespace vs::d3d
{
Gfx& gfx()
{
    static Gfx* g = new Gfx;  // never destroyed: the device may be gone when static destructors run
    return *g;
}

Result hr_fail(const char* what, HRESULT hr)
{
    char s[160];
    std::snprintf(s, sizeof s, "%s failed (0x%08lX)", what, static_cast<unsigned long>(hr));
    return Result(Err::GraphicsFailed, s);
}

DXGI_FORMAT typed(DXGI_FORMAT f)
{
    switch (f)
    {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
        case DXGI_FORMAT_B8G8R8X8_TYPELESS: return DXGI_FORMAT_B8G8R8X8_UNORM;
        case DXGI_FORMAT_R16G16B16A16_TYPELESS: return DXGI_FORMAT_R16G16B16A16_FLOAT;
        case DXGI_FORMAT_R32G32B32A32_TYPELESS: return DXGI_FORMAT_R32G32B32A32_FLOAT;
        case DXGI_FORMAT_R10G10B10A2_TYPELESS: return DXGI_FORMAT_R10G10B10A2_UNORM;
        default: return f;
    }
}

void Gfx::reset()
{
    resolved_.Reset();
    depth_.Reset();
    blend_.Reset();
    rs_.Reset();
    linear_.Reset();
    point_.Reset();
    cb_.Reset();
    ps_.Reset();
    vs_.Reset();
    ctx_.Reset();
    dev_.Reset();
}

Result Gfx::set(ID3D11Device* dev, ID3D11DeviceContext* ctx)
{
    if (!dev || !ctx) return Err::NoGraphics;
    if (dev_.Get() == dev && ctx_.Get() == ctx) return 0;
    reset();
    ++gen_;
    HRESULT hr = dev->CreateVertexShader(vs_blit_vs, sizeof vs_blit_vs, nullptr, &vs_);
    if (FAILED(hr)) return hr_fail("CreateVertexShader", hr);
    hr = dev->CreatePixelShader(vs_blit_ps, sizeof vs_blit_ps, nullptr, &ps_);
    if (FAILED(hr)) return hr_fail("CreatePixelShader", hr);

    D3D11_BUFFER_DESC bd{};
    bd.ByteWidth = 16;
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    hr = dev->CreateBuffer(&bd, nullptr, &cb_);
    if (FAILED(hr)) return hr_fail("CreateBuffer", hr);

    D3D11_SAMPLER_DESC sd{};
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    hr = dev->CreateSamplerState(&sd, &point_);
    sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    if (SUCCEEDED(hr)) hr = dev->CreateSamplerState(&sd, &linear_);
    if (FAILED(hr)) return hr_fail("CreateSamplerState", hr);

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    hr = dev->CreateRasterizerState(&rd, &rs_);
    if (FAILED(hr)) return hr_fail("CreateRasterizerState", hr);

    D3D11_BLEND_DESC ld{};
    ld.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    hr = dev->CreateBlendState(&ld, &blend_);
    if (FAILED(hr)) return hr_fail("CreateBlendState", hr);

    D3D11_DEPTH_STENCIL_DESC dd{};
    dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    hr = dev->CreateDepthStencilState(&dd, &depth_);
    if (FAILED(hr)) return hr_fail("CreateDepthStencilState", hr);

    dev_ = dev;
    ctx_ = ctx;
    return 0;
}

std::string Gfx::card() const
{
    ComPtr<IDXGIDevice> dx;
    ComPtr<IDXGIAdapter> ad;
    DXGI_ADAPTER_DESC d{};
    if (!dev_ || FAILED(dev_.As(&dx)) || FAILED(dx->GetAdapter(&ad)) || FAILED(ad->GetDesc(&d))) return "";
    char s[512] = {};
    WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, s, sizeof s - 1, nullptr, nullptr);
    return s;
}

Result Gfx::target_texture(ComPtr<ID3D11Texture2D>& tex, D3D11_TEXTURE2D_DESC& desc)
{
    if (!dev_) return Err::NoGraphics;
    ComPtr<ID3D11RenderTargetView> rtv;
    ctx_->OMGetRenderTargets(1, &rtv, nullptr);
    if (!rtv) return Result(Err::NoGraphics, "no surface is the render target");
    ComPtr<ID3D11Resource> res;
    rtv->GetResource(&res);
    if (FAILED(res.As(&tex))) return Result(Err::NoGraphics, "the render target is not a 2D texture");
    tex->GetDesc(&desc);
    if (desc.SampleDesc.Count > 1 || !(desc.BindFlags & D3D11_BIND_SHADER_RESOURCE))
    {
        const DXGI_FORMAT f = typed(desc.Format);
        const Result r = make_texture(resolved_, f, static_cast<int>(desc.Width), static_cast<int>(desc.Height), D3D11_USAGE_DEFAULT,
                                      D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0);
        if (r.failed()) return r;
        if (desc.SampleDesc.Count > 1) ctx_->ResolveSubresource(resolved_.Get(), 0, tex.Get(), 0, f);
        else ctx_->CopyResource(resolved_.Get(), tex.Get());
        tex = resolved_;
        tex->GetDesc(&desc);
    }
    return 0;
}

Result Gfx::make_texture(ComPtr<ID3D11Texture2D>& tex, DXGI_FORMAT fmt, int w, int h, D3D11_USAGE usage, UINT bind, UINT cpu, UINT misc)
{
    D3D11_TEXTURE2D_DESC d{};
    if (tex)
    {
        tex->GetDesc(&d);
        if (d.Format == fmt && d.Width == static_cast<UINT>(w) && d.Height == static_cast<UINT>(h) && d.Usage == usage) return 0;
        tex.Reset();
    }
    d = {};
    d.Width = static_cast<UINT>(w);
    d.Height = static_cast<UINT>(h);
    d.MipLevels = d.ArraySize = 1;
    d.Format = fmt;
    d.SampleDesc.Count = 1;
    d.Usage = usage;
    d.BindFlags = bind;
    d.CPUAccessFlags = cpu;
    d.MiscFlags = misc;
    const HRESULT hr = dev_->CreateTexture2D(&d, nullptr, &tex);
    return FAILED(hr) ? hr_fail("CreateTexture2D", hr) : Result();
}

Result Gfx::upload(ComPtr<ID3D11Texture2D>& tex, DXGI_FORMAT fmt, int w, int h, const void* data, unsigned pitch)
{
    if (!dev_) return Err::NoGraphics;
    const Result r = make_texture(tex, fmt, w, h, D3D11_USAGE_DYNAMIC, D3D11_BIND_SHADER_RESOURCE, D3D11_CPU_ACCESS_WRITE);
    if (r.failed()) return r;
    D3D11_MAPPED_SUBRESOURCE m{};
    const HRESULT hr = ctx_->Map(tex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m);
    if (FAILED(hr)) return hr_fail("Map", hr);
    const auto* s = static_cast<const std::uint8_t*>(data);
    auto* d = static_cast<std::uint8_t*>(m.pData);
    const unsigned row = pitch < m.RowPitch ? pitch : m.RowPitch;
    for (int y = 0; y < h; ++y) std::memcpy(d + static_cast<size_t>(y) * m.RowPitch, s + static_cast<size_t>(y) * pitch, row);
    ctx_->Unmap(tex.Get(), 0);
    return 0;
}

namespace
{
constexpr UINT kTargets = D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;
constexpr UINT kViewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;

// Everything blit() changes in GameMaker's context, put back at the end of the scope
struct Saved
{
    ID3D11DeviceContext* c;
    ComPtr<ID3D11RenderTargetView> rtv[kTargets];
    ComPtr<ID3D11DepthStencilView> dsv;
    UINT nvp = kViewports;
    D3D11_VIEWPORT vp[kViewports];
    ComPtr<ID3D11RasterizerState> rs;
    ComPtr<ID3D11BlendState> bs;
    FLOAT bf[4] = {};
    UINT mask = 0;
    ComPtr<ID3D11DepthStencilState> ds;
    UINT ref = 0;
    D3D11_PRIMITIVE_TOPOLOGY topo = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ComPtr<ID3D11InputLayout> il;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11GeometryShader> gs;
    ComPtr<ID3D11Buffer> cb;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11SamplerState> smp;

    explicit Saved(ID3D11DeviceContext* ctx) : c(ctx)
    {
        ID3D11RenderTargetView* r[kTargets] = {};
        c->OMGetRenderTargets(kTargets, r, &dsv);
        for (UINT i = 0; i < kTargets; ++i) rtv[i].Attach(r[i]);
        c->RSGetViewports(&nvp, vp);
        c->RSGetState(&rs);
        c->OMGetBlendState(&bs, bf, &mask);
        c->OMGetDepthStencilState(&ds, &ref);
        c->IAGetPrimitiveTopology(&topo);
        c->IAGetInputLayout(&il);
        c->VSGetShader(&vs, nullptr, nullptr);
        c->PSGetShader(&ps, nullptr, nullptr);
        c->GSGetShader(&gs, nullptr, nullptr);
        c->PSGetConstantBuffers(0, 1, &cb);
        c->PSGetShaderResources(0, 1, &srv);
        c->PSGetSamplers(0, 1, &smp);
    }
    Saved(const Saved&) = delete;
    Saved& operator=(const Saved&) = delete;
    ~Saved()
    {
        ID3D11RenderTargetView* r[kTargets];
        for (UINT i = 0; i < kTargets; ++i) r[i] = rtv[i].Get();
        ID3D11ShaderResourceView* none = nullptr;
        c->PSSetShaderResources(0, 1, &none);
        c->OMSetRenderTargets(kTargets, r, dsv.Get());
        c->RSSetViewports(nvp, vp);
        c->RSSetState(rs.Get());
        c->OMSetBlendState(bs.Get(), bf, mask);
        c->OMSetDepthStencilState(ds.Get(), ref);
        c->IASetPrimitiveTopology(topo);
        c->IASetInputLayout(il.Get());
        c->VSSetShader(vs.Get(), nullptr, 0);
        c->PSSetShader(ps.Get(), nullptr, 0);
        c->GSSetShader(gs.Get(), nullptr, 0);
        c->PSSetConstantBuffers(0, 1, cb.GetAddressOf());
        c->PSSetShaderResources(0, 1, srv.GetAddressOf());
        c->PSSetSamplers(0, 1, smp.GetAddressOf());
    }
};
}  // namespace

Result Gfx::blit(ID3D11Texture2D* src, ID3D11RenderTargetView* dst, int dst_w, int dst_h, int alpha_mode)
{
    if (!dev_ || !src) return Err::NoGraphics;
    D3D11_TEXTURE2D_DESC d{};
    src->GetDesc(&d);
    D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
    vd.Format = typed(d.Format);
    vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    vd.Texture2D.MipLevels = 1;
    ComPtr<ID3D11ShaderResourceView> srv;
    const HRESULT hr = dev_->CreateShaderResourceView(src, &vd, &srv);
    if (FAILED(hr)) return hr_fail("CreateShaderResourceView", hr);

    const Saved saved(ctx_.Get());
    ID3D11DeviceContext* c = ctx_.Get();
    ID3D11RenderTargetView* out = dst;
    if (!out)
    {
        out = saved.rtv[0].Get();
        if (!out) return Result(Err::NoGraphics, "no surface is the render target");
        ComPtr<ID3D11Resource> res;
        ComPtr<ID3D11Texture2D> t;
        out->GetResource(&res);
        if (FAILED(res.As(&t))) return Result(Err::NoGraphics, "the render target is not a 2D texture");
        D3D11_TEXTURE2D_DESC td{};
        t->GetDesc(&td);
        dst_w = static_cast<int>(td.Width);
        dst_h = static_cast<int>(td.Height);
    }
    const std::int32_t params[4] = {alpha_mode, 0, 0, 0};
    c->UpdateSubresource(cb_.Get(), 0, nullptr, params, 0, 0);
    // the target first: the source may still be bound as the target, and Direct3D would drop it as an input
    c->OMSetRenderTargets(1, &out, nullptr);
    const D3D11_VIEWPORT vp{0, 0, static_cast<float>(dst_w), static_cast<float>(dst_h), 0, 1};
    c->RSSetViewports(1, &vp);
    c->RSSetState(rs_.Get());
    const FLOAT bf[4] = {1, 1, 1, 1};
    c->OMSetBlendState(blend_.Get(), bf, 0xFFFFFFFFu);
    c->OMSetDepthStencilState(depth_.Get(), 0);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->IASetInputLayout(nullptr);
    c->VSSetShader(vs_.Get(), nullptr, 0);
    c->PSSetShader(ps_.Get(), nullptr, 0);
    c->GSSetShader(nullptr, nullptr, 0);
    c->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
    const bool same = static_cast<int>(d.Width) == dst_w && static_cast<int>(d.Height) == dst_h;
    c->PSSetSamplers(0, 1, same ? point_.GetAddressOf() : linear_.GetAddressOf());
    c->PSSetShaderResources(0, 1, srv.GetAddressOf());
    c->Draw(3, 0);
    return 0;
}
}  // namespace vs::d3d

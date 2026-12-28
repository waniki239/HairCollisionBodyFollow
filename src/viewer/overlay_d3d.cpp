// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 waniki239. This file is part of HairCollisionBodyFollow (see LICENSE).
// Developer tool, only on the branch tool/collision-viewer: draws wireframes over the finished picture, right before Present.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "overlay_d3d.h"

namespace {
    using namespace hcbf_viewer;
    using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);

    template <class T>
    class Com {
    public:
        Com() = default;
        Com(const Com&) = delete;
        Com& operator=(const Com&) = delete;
        ~Com() { Reset(); }
        void Reset()
        {
            if (p_)
                p_->Release();
            p_ = nullptr;
        }
        T* Get() const { return p_; }
        T** Put()
        {
            Reset();
            return &p_;
        }
        T* const* Array() const { return &p_; }
        T* operator->() const { return p_; }
        explicit operator bool() const { return p_ != nullptr; }

    private:
        T* p_{};
    };

    constexpr char kShader[] =
        "struct V { float4 p : POSITION; float4 c : COLOR; };"
        "struct P { float4 p : SV_POSITION; float4 c : COLOR; };"
        "P vs(V v) { P o; o.p = v.p; o.c = v.c; return o; }"
        "float4 ps(P i) : SV_TARGET { return i.c; }";

    struct Resources {
        Com<ID3D11Device> device;
        Com<ID3D11DeviceContext> context;
        Com<ID3D11VertexShader> vs;
        Com<ID3D11PixelShader> ps;
        Com<ID3D11InputLayout> layout;
        Com<ID3D11RasterizerState> front;
        Com<ID3D11RasterizerState> all;
        Com<ID3D11BlendState> blend;
        Com<ID3D11DepthStencilState> depth;
        Com<ID3D11Buffer> vertices;
        Com<ID3D11Buffer> indices;
        UINT vertexBytes{};
        UINT indexBytes{};
    };

    PresentFn g_present{};
    IDXGISwapChain* g_swapChain{};
    FillFrame g_fill{};
    ID3D11RenderTargetView* g_gameView{};
    LogLine g_log{};
    Resources* g_resources{};  // never freed: the game may tear D3D down before this DLL
    Frame* g_frame{};
    bool g_failed{};

    bool Check(HRESULT result, const char* what)
    {
        if (SUCCEEDED(result))
            return true;
        char line[128];
        std::snprintf(line, sizeof(line), "%s failed (0x%08lX); the viewer is off", what, static_cast<unsigned long>(result));
        g_log(line);
        g_failed = true;
        return false;
    }

    bool Create(IDXGISwapChain* swapChain)
    {
        auto& r = *g_resources;
        if (r.depth)
            return true;
        if (!Check(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(r.device.Put())), "GetDevice"))
            return false;
        r.device->GetImmediateContext(r.context.Put());
        Com<ID3DBlob> vs, ps, errors;
        if (!Check(D3DCompile(kShader, sizeof(kShader) - 1, "viewer", nullptr, nullptr, "vs", "vs_4_0", 0, 0, vs.Put(), errors.Put()), "vertex shader") ||
            !Check(D3DCompile(kShader, sizeof(kShader) - 1, "viewer", nullptr, nullptr, "ps", "ps_4_0", 0, 0, ps.Put(), errors.Put()), "pixel shader") ||
            !Check(r.device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, r.vs.Put()), "CreateVertexShader") ||
            !Check(r.device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, r.ps.Put()), "CreatePixelShader"))
            return false;
        const D3D11_INPUT_ELEMENT_DESC elements[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        if (!Check(r.device->CreateInputLayout(elements, 2, vs->GetBufferPointer(), vs->GetBufferSize(), r.layout.Put()), "CreateInputLayout"))
            return false;
        D3D11_RASTERIZER_DESC raster{};
        raster.FillMode = D3D11_FILL_WIREFRAME;
        raster.CullMode = D3D11_CULL_BACK;
        raster.FrontCounterClockwise = TRUE;  // meshes of the game are counter-clockwise seen from outside
        raster.DepthClipEnable = TRUE;
        if (!Check(r.device->CreateRasterizerState(&raster, r.front.Put()), "CreateRasterizerState"))
            return false;
        raster.CullMode = D3D11_CULL_NONE;
        if (!Check(r.device->CreateRasterizerState(&raster, r.all.Put()), "CreateRasterizerState"))
            return false;
        D3D11_BLEND_DESC blend{};
        auto& target = blend.RenderTarget[0];
        target.BlendEnable = TRUE;
        target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        target.BlendOp = D3D11_BLEND_OP_ADD;
        target.SrcBlendAlpha = D3D11_BLEND_ZERO;
        target.DestBlendAlpha = D3D11_BLEND_ONE;
        target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (!Check(r.device->CreateBlendState(&blend, r.blend.Put()), "CreateBlendState"))
            return false;
        const D3D11_DEPTH_STENCIL_DESC depth{};  // no depth test
        return Check(r.device->CreateDepthStencilState(&depth, r.depth.Put()), "CreateDepthStencilState");
    }

    bool Upload(Com<ID3D11Buffer>& buffer, UINT& capacity, const void* data, std::size_t bytes, UINT bind)
    {
        auto& r = *g_resources;
        if (!buffer || capacity < bytes) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = static_cast<UINT>((std::max<std::size_t>(bytes, 65536) * 2 + 15) & ~std::size_t{15});
            desc.Usage = D3D11_USAGE_DYNAMIC;
            desc.BindFlags = bind;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (!Check(r.device->CreateBuffer(&desc, nullptr, buffer.Put()), "CreateBuffer"))
                return false;
            capacity = desc.ByteWidth;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (!Check(r.context->Map(buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Map"))
            return false;
        std::memcpy(mapped.pData, data, bytes);
        r.context->Unmap(buffer.Get(), 0);
        return true;
    }

    // Everything Draw changes, put back afterwards.
    class SavedState {
    public:
        explicit SavedState(ID3D11DeviceContext* c) : c_(c)
        {
            c->IAGetInputLayout(layout_.Put());
            c->IAGetVertexBuffers(0, 1, vb_.Put(), &stride_, &offset_);
            c->IAGetIndexBuffer(ib_.Put(), &ibFormat_, &ibOffset_);
            c->IAGetPrimitiveTopology(&topology_);
            c->RSGetState(raster_.Put());
            c->RSGetViewports(&viewports_, viewport_);
            c->OMGetRenderTargets(kTargets, targets_, dsv_.Put());
            c->OMGetBlendState(blend_.Put(), factor_, &mask_);
            c->OMGetDepthStencilState(depth_.Put(), &ref_);
            c->VSGetShader(vs_.Put(), nullptr, nullptr);
            c->PSGetShader(ps_.Put(), nullptr, nullptr);
            c->GSGetShader(gs_.Put(), nullptr, nullptr);
            c->HSGetShader(hs_.Put(), nullptr, nullptr);
            c->DSGetShader(ds_.Put(), nullptr, nullptr);
        }
        ~SavedState()
        {
            c_->IASetInputLayout(layout_.Get());
            c_->IASetVertexBuffers(0, 1, vb_.Array(), &stride_, &offset_);
            c_->IASetIndexBuffer(ib_.Get(), ibFormat_, ibOffset_);
            c_->IASetPrimitiveTopology(topology_);
            c_->RSSetState(raster_.Get());
            c_->RSSetViewports(viewports_, viewport_);
            c_->OMSetRenderTargets(kTargets, targets_, dsv_.Get());
            c_->OMSetBlendState(blend_.Get(), factor_, mask_);
            c_->OMSetDepthStencilState(depth_.Get(), ref_);
            c_->VSSetShader(vs_.Get(), nullptr, 0);
            c_->PSSetShader(ps_.Get(), nullptr, 0);
            c_->GSSetShader(gs_.Get(), nullptr, 0);
            c_->HSSetShader(hs_.Get(), nullptr, 0);
            c_->DSSetShader(ds_.Get(), nullptr, 0);
            for (auto* target : targets_) {
                if (target)
                    target->Release();
            }
        }
        SavedState(const SavedState&) = delete;
        SavedState& operator=(const SavedState&) = delete;

    private:
        static constexpr UINT kTargets = D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;
        static constexpr UINT kViewports = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
        ID3D11DeviceContext* c_;
        Com<ID3D11InputLayout> layout_;
        Com<ID3D11Buffer> vb_, ib_;
        UINT stride_{}, offset_{}, ibOffset_{};
        DXGI_FORMAT ibFormat_{};
        D3D11_PRIMITIVE_TOPOLOGY topology_{};
        Com<ID3D11RasterizerState> raster_;
        UINT viewports_{kViewports};
        D3D11_VIEWPORT viewport_[kViewports]{};
        ID3D11RenderTargetView* targets_[kTargets]{};
        Com<ID3D11DepthStencilView> dsv_;
        Com<ID3D11BlendState> blend_;
        float factor_[4]{};
        UINT mask_{};
        Com<ID3D11DepthStencilState> depth_;
        UINT ref_{};
        Com<ID3D11VertexShader> vs_;
        Com<ID3D11PixelShader> ps_;
        Com<ID3D11GeometryShader> gs_;
        Com<ID3D11HullShader> hs_;
        Com<ID3D11DomainShader> ds_;
    };

    void Draw(IDXGISwapChain* swapChain)
    {
        if (!Create(swapChain))
            return;
        auto& r = *g_resources;
        const auto& frame = *g_frame;
        Com<ID3D11Texture2D> back;
        Com<ID3D11RenderTargetView> view;
        if (!Check(swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(back.Put())), "GetBuffer") ||
            !Check(r.device->CreateRenderTargetView(back.Get(), nullptr, view.Put()), "CreateRenderTargetView") ||
            !Upload(r.vertices, r.vertexBytes, frame.vertices.data(), frame.vertices.size() * sizeof(Vertex), D3D11_BIND_VERTEX_BUFFER) ||
            !Upload(r.indices, r.indexBytes, frame.indices.data(), frame.indices.size() * sizeof(std::uint32_t), D3D11_BIND_INDEX_BUFFER))
            return;
        D3D11_TEXTURE2D_DESC desc{};
        back->GetDesc(&desc);

        auto* c = r.context.Get();
        SavedState saved(c);
        const UINT stride = sizeof(Vertex), offset = 0;
        const float factor[4]{};
        c->OMSetRenderTargets(1, view.Array(), nullptr);
        c->OMSetBlendState(r.blend.Get(), factor, 0xFFFFFFFF);
        c->OMSetDepthStencilState(r.depth.Get(), 0);
        c->IASetInputLayout(r.layout.Get());
        c->IASetVertexBuffers(0, 1, r.vertices.Array(), &stride, &offset);
        c->IASetIndexBuffer(r.indices.Get(), DXGI_FORMAT_R32_UINT, 0);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->RSSetState(frame.frontFacesOnly ? r.front.Get() : r.all.Get());
        c->VSSetShader(r.vs.Get(), nullptr, 0);
        c->PSSetShader(r.ps.Get(), nullptr, 0);
        c->GSSetShader(nullptr, nullptr, 0);
        c->HSSetShader(nullptr, nullptr, 0);
        c->DSSetShader(nullptr, nullptr, 0);
        D3D11_VIEWPORT viewport{0.0f, 0.0f, static_cast<float>(desc.Width), static_cast<float>(desc.Height), 0.0f, 1.0f};
        c->RSSetViewports(1, &viewport);
        c->DrawIndexed(static_cast<UINT>(frame.indices.size()), 0, 0);
        if (desc.Height >= 1400) {  // one pixel is hard to see there
            viewport.TopLeftX = 1.0f;
            c->RSSetViewports(1, &viewport);
            c->DrawIndexed(static_cast<UINT>(frame.indices.size()), 0, 0);
        }
        if (frame.report) {
            Com<ID3D11Resource> game;
            if (g_gameView)
                g_gameView->GetResource(game.Put());
            Com<ID3D11Device> gameDevice;
            if (g_gameView)
                g_gameView->GetDevice(gameDevice.Put());
            char line[320];
            std::snprintf(line, sizeof(line),
                "drawn: back buffer %ux%u format=%u samples=%u bind=0x%X, game target %s, same device=%d, removed=0x%08lX, indices=%zu",
                desc.Width, desc.Height, static_cast<unsigned>(desc.Format), desc.SampleDesc.Count, desc.BindFlags,
                !game ? "unknown" : game.Get() == static_cast<ID3D11Resource*>(back.Get()) ? "is the back buffer" : "is another texture",
                gameDevice.Get() == r.device.Get(), static_cast<unsigned long>(r.device->GetDeviceRemovedReason()), frame.indices.size());
            g_log(line);
        }
    }

    HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* swapChain, UINT interval, UINT flags)
    {
        if (swapChain == g_swapChain && !g_failed && !(flags & DXGI_PRESENT_TEST)) {
            try {
                g_frame->vertices.clear();
                g_frame->indices.clear();
                g_frame->report = false;
                if (g_fill(*g_frame) && !g_frame->vertices.empty() && !g_frame->indices.empty())
                    Draw(swapChain);
            } catch (...) {
                g_failed = true;
                g_log("exception while drawing; the viewer is off");
            }
        }
        return g_present(swapChain, interval, flags);
    }
}

bool hcbf_viewer::InstallOverlay(void* swapChain, void* gameView, FillFrame fill, LogLine log)
{
    if (!swapChain || !fill || !log || g_swapChain)
        return false;
    g_swapChain = static_cast<IDXGISwapChain*>(swapChain);
    g_fill = fill;
    g_gameView = static_cast<ID3D11RenderTargetView*>(gameView);
    g_log = log;
    g_resources = new Resources();
    g_frame = new Frame();
    constexpr std::size_t kPresentSlot = 8;  // IUnknown 3, IDXGIObject 4, IDXGIDeviceSubObject 1
    void** slot = *static_cast<void***>(swapChain) + kPresentSlot;
    DWORD old = 0;
    if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old))
        return false;
    std::memcpy(&g_present, slot, sizeof(void*));
    const PresentFn hook = &HookedPresent;
    void* replacement = nullptr;
    std::memcpy(&replacement, &hook, sizeof(void*));
    InterlockedExchangePointer(slot, replacement);
    VirtualProtect(slot, sizeof(void*), old, &old);
    return true;
}

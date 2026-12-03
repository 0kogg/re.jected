#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <dshow.h>
#include <dvdmedia.h>
#include <objbase.h>
#include <initguid.h>

#include "../SharedVideoBuffer.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <new>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// {9B6C4E12-7F3A-4E2B-8D9A-5E107CA00711}
DEFINE_GUID(CLSID_REjectedVirtualCam,
            0x9b6c4e12, 0x7f3a, 0x4e2b, 0x8d, 0x9a, 0x5e, 0x10, 0x7c, 0xa0, 0x07, 0x11);

namespace {

HMODULE g_module = nullptr;
std::atomic<LONG> g_dllRefCount{0};

constexpr wchar_t kFilterName[] = L"RE:jected Virtual Camera";
constexpr wchar_t kPinId[] = L"Capture";
constexpr wchar_t kClsidStr[] = L"{9B6C4E12-7F3A-4E2B-8D9A-5E107CA00711}";

struct VideoPreset {
    int width;
    int height;
    REFERENCE_TIME avgTimePerFrame;
};

constexpr std::array<VideoPreset, 4> kPresets{{
    {1920, 1080, 166667}, // 60 fps
    {1920, 1080, 333333}, // 30 fps
    {1280, 720, 166667},  // 60 fps
    {1280, 720, 333333},  // 30 fps
}};

constexpr int kMinWidth = 160;
constexpr int kMinHeight = 120;
constexpr REFERENCE_TIME kMinInterval = 166666;
constexpr REFERENCE_TIME kMaxInterval = 1000000;

AM_MEDIA_TYPE* allocYuy2MediaType(int width, int height, REFERENCE_TIME avgTime) {
    if (width < kMinWidth || height < kMinHeight
        || width > rejected::virtualcam::kMaxWidth || height > rejected::virtualcam::kMaxHeight
        || (width & 1) != 0 || (height & 1) != 0
        || avgTime <= 0) {
        return nullptr;
    }

    auto* mt = static_cast<AM_MEDIA_TYPE*>(CoTaskMemAlloc(sizeof(AM_MEDIA_TYPE)));
    if (!mt)
        return nullptr;
    std::memset(mt, 0, sizeof(AM_MEDIA_TYPE));

    auto* vih = static_cast<VIDEOINFOHEADER*>(CoTaskMemAlloc(sizeof(VIDEOINFOHEADER)));
    if (!vih) {
        CoTaskMemFree(mt);
        return nullptr;
    }
    std::memset(vih, 0, sizeof(VIDEOINFOHEADER));

    const std::size_t imageBytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 2U;
    const DWORD imageSize = static_cast<DWORD>(imageBytes);
    vih->rcSource = {0, 0, width, height};
    vih->rcTarget = {0, 0, width, height};
    vih->dwBitRate = static_cast<DWORD>(
        (static_cast<std::uint64_t>(imageSize) * 8ULL * 10000000ULL)
        / static_cast<std::uint64_t>(avgTime));
    vih->AvgTimePerFrame = avgTime;
    vih->bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    vih->bmiHeader.biWidth = width;
    vih->bmiHeader.biHeight = height;
    vih->bmiHeader.biPlanes = 1;
    vih->bmiHeader.biBitCount = 16;
    vih->bmiHeader.biCompression = MAKEFOURCC('Y', 'U', 'Y', '2');
    vih->bmiHeader.biSizeImage = imageSize;

    mt->majortype = MEDIATYPE_Video;
    mt->subtype = MEDIASUBTYPE_YUY2;
    mt->bFixedSizeSamples = TRUE;
    mt->bTemporalCompression = FALSE;
    mt->lSampleSize = static_cast<ULONG>(imageSize);
    mt->formattype = FORMAT_VideoInfo;
    mt->cbFormat = sizeof(VIDEOINFOHEADER);
    mt->pbFormat = reinterpret_cast<BYTE*>(vih);
    return mt;
}

void freeMediaTypeMembers(AM_MEDIA_TYPE& mt) noexcept {
    if (mt.cbFormat && mt.pbFormat) {
        CoTaskMemFree(mt.pbFormat);
        mt.pbFormat = nullptr;
        mt.cbFormat = 0;
    }
    if (mt.pUnk) {
        mt.pUnk->Release();
        mt.pUnk = nullptr;
    }
}

void freeMediaType(AM_MEDIA_TYPE* mt) noexcept {
    if (!mt)
        return;
    freeMediaTypeMembers(*mt);
    CoTaskMemFree(mt);
}

bool copyMediaType(AM_MEDIA_TYPE& dst, const AM_MEDIA_TYPE& src) {
    std::memset(&dst, 0, sizeof(AM_MEDIA_TYPE));
    dst = src;
    dst.pbFormat = nullptr;
    if (dst.pUnk)
        dst.pUnk->AddRef();
    if (src.cbFormat > 0 && src.pbFormat) {
        dst.pbFormat = static_cast<BYTE*>(CoTaskMemAlloc(src.cbFormat));
        if (!dst.pbFormat) {
            if (dst.pUnk)
                dst.pUnk->Release();
            std::memset(&dst, 0, sizeof(AM_MEDIA_TYPE));
            return false;
        }
        std::memcpy(dst.pbFormat, src.pbFormat, src.cbFormat);
    } else {
        dst.cbFormat = 0;
    }
    return true;
}

bool isValidSubRect(const RECT& r, LONG width, LONG height) noexcept {
    if (r.left == 0 && r.top == 0 && r.right == 0 && r.bottom == 0)
        return true;
    return r.left >= 0 && r.top >= 0 && r.right <= width && r.bottom <= height
        && r.right > r.left && r.bottom > r.top;
}

bool isValidYuy2MediaType(const AM_MEDIA_TYPE* mt, VideoPreset* outPreset = nullptr) {
    if (!mt || mt->majortype != MEDIATYPE_Video || mt->subtype != MEDIASUBTYPE_YUY2)
        return false;
    if (!mt->bFixedSizeSamples || mt->bTemporalCompression)
        return false;
    if (mt->formattype != FORMAT_VideoInfo || mt->cbFormat < sizeof(VIDEOINFOHEADER) || !mt->pbFormat)
        return false;

    const auto* vih = reinterpret_cast<const VIDEOINFOHEADER*>(mt->pbFormat);
    const auto& bih = vih->bmiHeader;
    if (bih.biSize < sizeof(BITMAPINFOHEADER) || bih.biPlanes != 1 || bih.biBitCount != 16
        || bih.biCompression != MAKEFOURCC('Y', 'U', 'Y', '2')) {
        return false;
    }

    const LONG w = bih.biWidth;
    const LONG h = bih.biHeight;
    if (w < kMinWidth || h < kMinHeight
        || w > rejected::virtualcam::kMaxWidth || h > rejected::virtualcam::kMaxHeight
        || (w & 1) != 0 || (h & 1) != 0) {
        return false;
    }

    if (!isValidSubRect(vih->rcSource, w, h) || !isValidSubRect(vih->rcTarget, w, h))
        return false;

    const std::size_t expectedBytes = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 2U;
    if (bih.biSizeImage != 0 && static_cast<std::size_t>(bih.biSizeImage) != expectedBytes)
        return false;
    if (mt->lSampleSize != 0 && static_cast<std::size_t>(mt->lSampleSize) != expectedBytes)
        return false;

    const REFERENCE_TIME interval = vih->AvgTimePerFrame;
    if (interval != 0 && (interval < kMinInterval || interval > kMaxInterval))
        return false;

    if (outPreset) {
        outPreset->width = static_cast<int>(w);
        outPreset->height = static_cast<int>(h);
        outPreset->avgTimePerFrame = interval != 0 ? interval : kPresets[0].avgTimePerFrame;
    }
    return true;
}

void writeStandbyYuy2(std::uint8_t* dst, int width, int height) {
    const std::size_t stride = static_cast<std::size_t>(width) * 2U;
    for (int y = 0; y < height; ++y) {
        auto* row = dst + static_cast<std::size_t>(y) * stride;
        const bool accentStripe = (y < 4) || (y >= height - 4);
        const std::uint8_t luma = accentStripe ? 84 : 20;
        const std::uint8_t u = accentStripe ? 105 : 128;
        const std::uint8_t v = accentStripe ? 215 : 128;
        for (int x = 0; x < width; x += 2) {
            row[x * 2 + 0] = luma;
            row[x * 2 + 1] = u;
            row[x * 2 + 2] = luma;
            row[x * 2 + 3] = v;
        }
    }
}

void scaleYuy2Into(const std::uint8_t* src, int srcW, int srcH, int srcStride,
                   std::uint8_t* dst, int dstW, int dstH) {
    const std::size_t dstStride = static_cast<std::size_t>(dstW) * 2U;
    if (srcW == dstW && srcH == dstH) {
        for (int y = 0; y < dstH; ++y) {
            std::memcpy(dst + static_cast<std::size_t>(y) * dstStride,
                        src + static_cast<std::size_t>(y) * static_cast<std::size_t>(srcStride),
                        dstStride);
        }
        return;
    }
    const int dstPairs = dstW / 2;
    const int srcPairs = srcW / 2;
    for (int oy = 0; oy < dstH; ++oy) {
        const int sy = (oy * srcH) / dstH;
        const auto* sRow = src + static_cast<std::size_t>(sy) * static_cast<std::size_t>(srcStride);
        auto* dRow = dst + static_cast<std::size_t>(oy) * dstStride;
        for (int ox = 0; ox < dstPairs; ++ox) {
            const int sx = (ox * srcPairs) / dstPairs;
            std::memcpy(dRow + static_cast<std::size_t>(ox) * 4U,
                        sRow + static_cast<std::size_t>(sx) * 4U, 4U);
        }
    }
}

std::wstring currentModulePath() {
    std::wstring buf(MAX_PATH, L'\0');
    for (int attempt = 0; attempt < 6; ++attempt) {
        const DWORD len = GetModuleFileNameW(g_module, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0)
            return {};
        if (len < buf.size() - 1) {
            buf.resize(len);
            return buf;
        }
        buf.resize(buf.size() * 2U, L'\0');
    }
    return {};
}

class VirtualCamFilter;

class EnumMediaTypes final : public IEnumMediaTypes {
public:
    explicit EnumMediaTypes(ULONG index = 0) : m_index(index) {
        g_dllRefCount.fetch_add(1, std::memory_order_relaxed);
    }
    ~EnumMediaTypes() {
        g_dllRefCount.fetch_sub(1, std::memory_order_relaxed);
    }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IEnumMediaTypes) {
            *ppv = static_cast<IEnumMediaTypes*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override {
        return static_cast<ULONG>(m_refs.fetch_add(1, std::memory_order_relaxed) + 1);
    }
    STDMETHODIMP_(ULONG) Release() override {
        const LONG left = m_refs.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (left == 0)
            delete this;
        return static_cast<ULONG>(left);
    }

    STDMETHODIMP Next(ULONG cMediaTypes, AM_MEDIA_TYPE** ppMediaTypes, ULONG* pcFetched) override {
        if (pcFetched)
            *pcFetched = 0;
        if (!ppMediaTypes || (cMediaTypes != 1 && !pcFetched))
            return E_POINTER;
        for (ULONG i = 0; i < cMediaTypes; ++i)
            ppMediaTypes[i] = nullptr;

        constexpr ULONG total = static_cast<ULONG>(kPresets.size());
        ULONG fetched = 0;
        while (fetched < cMediaTypes && m_index < total) {
            const auto& preset = kPresets[m_index];
            auto* mt = allocYuy2MediaType(preset.width, preset.height, preset.avgTimePerFrame);
            if (!mt) {
                for (ULONG j = 0; j < fetched; ++j) {
                    freeMediaType(ppMediaTypes[j]);
                    ppMediaTypes[j] = nullptr;
                }
                m_index -= fetched;
                return E_OUTOFMEMORY;
            }
            ppMediaTypes[fetched++] = mt;
            ++m_index;
        }
        if (pcFetched)
            *pcFetched = fetched;
        return fetched == cMediaTypes ? S_OK : S_FALSE;
    }
    STDMETHODIMP Skip(ULONG cMediaTypes) override {
        constexpr ULONG total = static_cast<ULONG>(kPresets.size());
        const ULONG remaining = m_index < total ? (total - m_index) : 0;
        if (cMediaTypes <= remaining) {
            m_index += cMediaTypes;
            return S_OK;
        }
        m_index = total;
        return S_FALSE;
    }
    STDMETHODIMP Reset() override {
        m_index = 0;
        return S_OK;
    }
    STDMETHODIMP Clone(IEnumMediaTypes** ppEnum) override {
        if (!ppEnum)
            return E_POINTER;
        *ppEnum = new (std::nothrow) EnumMediaTypes(m_index);
        return *ppEnum ? S_OK : E_OUTOFMEMORY;
    }

private:
    std::atomic<LONG> m_refs{1};
    ULONG m_index{0};
};

class VirtualCamPin final : public IPin, public IAMStreamConfig, public IKsPropertySet {
public:
    explicit VirtualCamPin(VirtualCamFilter* filter);
    ~VirtualCamPin();

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override;
    STDMETHODIMP_(ULONG) Release() override;

    // IPin
    STDMETHODIMP Connect(IPin* pReceivePin, const AM_MEDIA_TYPE* pmt) override;
    STDMETHODIMP ReceiveConnection(IPin* pConnector, const AM_MEDIA_TYPE* pmt) override;
    STDMETHODIMP Disconnect() override;
    STDMETHODIMP ConnectedTo(IPin** pPin) override;
    STDMETHODIMP ConnectionMediaType(AM_MEDIA_TYPE* pmt) override;
    STDMETHODIMP QueryPinInfo(PIN_INFO* pInfo) override;
    STDMETHODIMP QueryDirection(PIN_DIRECTION* pPinDir) override;
    STDMETHODIMP QueryId(LPWSTR* Id) override;
    STDMETHODIMP QueryAccept(const AM_MEDIA_TYPE* pmt) override;
    STDMETHODIMP EnumMediaTypes(IEnumMediaTypes** ppEnum) override;
    STDMETHODIMP QueryInternalConnections(IPin** apPin, ULONG* nPin) override;
    STDMETHODIMP EndOfStream() override { return S_OK; }
    STDMETHODIMP BeginFlush() override { return S_OK; }
    STDMETHODIMP EndFlush() override { return S_OK; }
    STDMETHODIMP NewSegment(REFERENCE_TIME, REFERENCE_TIME, double) override { return S_OK; }

    // IAMStreamConfig
    STDMETHODIMP SetFormat(AM_MEDIA_TYPE* pmt) override;
    STDMETHODIMP GetFormat(AM_MEDIA_TYPE** ppmt) override;
    STDMETHODIMP GetNumberOfCapabilities(int* piCount, int* piSize) override;
    STDMETHODIMP GetStreamCaps(int iIndex, AM_MEDIA_TYPE** ppmt, BYTE* pSCC) override;

    // IKsPropertySet
    STDMETHODIMP Set(REFGUID, DWORD, LPVOID, DWORD, LPVOID, DWORD) override { return E_NOTIMPL; }
    STDMETHODIMP Get(REFGUID guidPropSet, DWORD dwPropID, LPVOID, DWORD,
                     LPVOID pPropData, DWORD cbPropData, DWORD* pcbReturned) override;
    STDMETHODIMP QuerySupported(REFGUID guidPropSet, DWORD dwPropID, DWORD* pTypeSupport) override;

    HRESULT startStreaming(REFERENCE_TIME startTime);
    void stopStreaming();
    void forceDisconnect();

private:
    HRESULT negotiateAndCommitPeer(IPin* receivePin, const AM_MEDIA_TYPE* mt,
                                   IMemInputPin** outMemInput, IMemAllocator** outAllocator);
    HRESULT reconnectWithPreset(const VideoPreset& preset);
    void workerLoop(std::stop_token stop);

    VirtualCamFilter* m_filter;
    std::mutex m_mutex;
    IPin* m_connectedPin{};
    IMemInputPin* m_memInput{};
    IMemAllocator* m_allocator{};
    VideoPreset m_activePreset{kPresets[0]};
    AM_MEDIA_TYPE* m_mediaType{};
    REFERENCE_TIME m_streamBaseTime{0};
    std::jthread m_worker;
};

class EnumPins final : public IEnumPins {
public:
    EnumPins(VirtualCamFilter* filter, ULONG index = 0);
    ~EnumPins();

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
    STDMETHODIMP_(ULONG) AddRef() override {
        return static_cast<ULONG>(m_refs.fetch_add(1, std::memory_order_relaxed) + 1);
    }
    STDMETHODIMP_(ULONG) Release() override {
        const LONG left = m_refs.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (left == 0)
            delete this;
        return static_cast<ULONG>(left);
    }

    STDMETHODIMP Next(ULONG cPins, IPin** ppPins, ULONG* pcFetched) override;
    STDMETHODIMP Skip(ULONG cPins) override;
    STDMETHODIMP Reset() override { m_index = 0; return S_OK; }
    STDMETHODIMP Clone(IEnumPins** ppEnum) override;

private:
    std::atomic<LONG> m_refs{1};
    VirtualCamFilter* m_filter;
    ULONG m_index{0};
};

class VirtualCamFilter final : public IBaseFilter, public IAMFilterMiscFlags {
public:
    VirtualCamFilter() : m_pin(this) {
        g_dllRefCount.fetch_add(1, std::memory_order_relaxed);
    }
    ~VirtualCamFilter() {
        m_pin.stopStreaming();
        m_pin.forceDisconnect();
        IReferenceClock* clock = nullptr;
        {
            std::lock_guard lock(m_metaMutex);
            clock = std::exchange(m_clock, nullptr);
        }
        if (clock)
            clock->Release();
        g_dllRefCount.fetch_sub(1, std::memory_order_relaxed);
    }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IPersist || riid == IID_IMediaFilter || riid == IID_IBaseFilter) {
            *ppv = static_cast<IBaseFilter*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == IID_IAMFilterMiscFlags) {
            *ppv = static_cast<IAMFilterMiscFlags*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override {
        return static_cast<ULONG>(m_refs.fetch_add(1, std::memory_order_relaxed) + 1);
    }
    STDMETHODIMP_(ULONG) Release() override {
        const LONG left = m_refs.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (left == 0)
            delete this;
        return static_cast<ULONG>(left);
    }

    // IPersist
    STDMETHODIMP GetClassID(CLSID* pClassID) override {
        if (!pClassID)
            return E_POINTER;
        *pClassID = CLSID_REjectedVirtualCam;
        return S_OK;
    }

    // IMediaFilter
    STDMETHODIMP Stop() override {
        std::lock_guard lock(m_transitionMutex);
        m_state.store(State_Stopped, std::memory_order_release);
        m_pin.stopStreaming();
        return S_OK;
    }
    STDMETHODIMP Pause() override {
        std::lock_guard lock(m_transitionMutex);
        if (m_state.load(std::memory_order_acquire) == State_Running)
            m_pin.stopStreaming();
        m_state.store(State_Paused, std::memory_order_release);
        return S_OK;
    }
    STDMETHODIMP Run(REFERENCE_TIME tStart) override {
        std::lock_guard lock(m_transitionMutex);
        if (m_state.load(std::memory_order_acquire) != State_Running) {
            const HRESULT hr = m_pin.startStreaming(tStart);
            if (FAILED(hr))
                return hr;
        }
        m_state.store(State_Running, std::memory_order_release);
        return S_OK;
    }
    STDMETHODIMP GetState(DWORD, FILTER_STATE* State) override {
        if (!State)
            return E_POINTER;
        *State = m_state.load(std::memory_order_acquire);
        return S_OK;
    }
    STDMETHODIMP SetSyncSource(IReferenceClock* pClock) override {
        if (pClock)
            pClock->AddRef();
        IReferenceClock* oldClock = nullptr;
        {
            std::lock_guard lock(m_metaMutex);
            oldClock = m_clock;
            m_clock = pClock;
        }
        if (oldClock)
            oldClock->Release();
        return S_OK;
    }
    STDMETHODIMP GetSyncSource(IReferenceClock** pClock) override {
        if (!pClock)
            return E_POINTER;
        std::lock_guard lock(m_metaMutex);
        *pClock = m_clock;
        if (*pClock)
            (*pClock)->AddRef();
        return S_OK;
    }

    // IBaseFilter
    STDMETHODIMP EnumPins(IEnumPins** ppEnum) override {
        if (!ppEnum)
            return E_POINTER;
        *ppEnum = new (std::nothrow) EnumPins(this);
        return *ppEnum ? S_OK : E_OUTOFMEMORY;
    }
    STDMETHODIMP FindPin(LPCWSTR Id, IPin** ppPin) override {
        if (!ppPin)
            return E_POINTER;
        if (Id && std::wcscmp(Id, kPinId) == 0) {
            *ppPin = static_cast<IPin*>(&m_pin);
            AddRef();
            return S_OK;
        }
        *ppPin = nullptr;
        return VFW_E_NOT_FOUND;
    }
    STDMETHODIMP QueryFilterInfo(FILTER_INFO* pInfo) override {
        if (!pInfo)
            return E_POINTER;
        std::lock_guard lock(m_metaMutex);
        wcsncpy_s(pInfo->achName, m_name.data(), _TRUNCATE);
        pInfo->pGraph = m_graph;
        if (pInfo->pGraph)
            pInfo->pGraph->AddRef();
        return S_OK;
    }
    STDMETHODIMP JoinFilterGraph(IFilterGraph* pGraph, LPCWSTR pName) override {
        std::lock_guard lock(m_metaMutex);
        m_graph = pGraph;
        if (pName)
            wcsncpy_s(m_name.data(), m_name.size(), pName, _TRUNCATE);
        else
            wcsncpy_s(m_name.data(), m_name.size(), kFilterName, _TRUNCATE);
        return S_OK;
    }
    STDMETHODIMP QueryVendorInfo(LPWSTR* pVendorInfo) override {
        if (!pVendorInfo)
            return E_POINTER;
        constexpr wchar_t vendor[] = L"RE:jected Capture";
        *pVendorInfo = static_cast<LPWSTR>(CoTaskMemAlloc(sizeof(vendor)));
        if (!*pVendorInfo)
            return E_OUTOFMEMORY;
        std::memcpy(*pVendorInfo, vendor, sizeof(vendor));
        return S_OK;
    }

    // IAMFilterMiscFlags
    STDMETHODIMP_(ULONG) GetMiscFlags() override { return AM_FILTER_MISC_FLAGS_IS_SOURCE; }

    IPin* capturePin() { return &m_pin; }
    bool isStopped() const noexcept {
        return m_state.load(std::memory_order_acquire) == State_Stopped;
    }

    IReferenceClock* refClock() {
        std::lock_guard lock(m_metaMutex);
        if (m_clock)
            m_clock->AddRef();
        return m_clock;
    }

private:
    std::atomic<LONG> m_refs{1};
    std::mutex m_transitionMutex;
    std::mutex m_metaMutex;
    std::atomic<FILTER_STATE> m_state{State_Stopped};
    IFilterGraph* m_graph{};
    IReferenceClock* m_clock{};
    std::array<wchar_t, MAX_FILTER_NAME> m_name{L"RE:jected Virtual Camera"};
    VirtualCamPin m_pin;
};

VirtualCamPin::VirtualCamPin(VirtualCamFilter* filter) : m_filter(filter) {
    m_mediaType = allocYuy2MediaType(m_activePreset.width, m_activePreset.height,
                                     m_activePreset.avgTimePerFrame);
}

VirtualCamPin::~VirtualCamPin() {
    stopStreaming();
    forceDisconnect();
    freeMediaType(m_mediaType);
    m_mediaType = nullptr;
}

STDMETHODIMP VirtualCamPin::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv)
        return E_POINTER;
    if (riid == IID_IUnknown || riid == IID_IPin) {
        *ppv = static_cast<IPin*>(this);
        AddRef();
        return S_OK;
    }
    if (riid == IID_IAMStreamConfig) {
        *ppv = static_cast<IAMStreamConfig*>(this);
        AddRef();
        return S_OK;
    }
    if (riid == IID_IKsPropertySet) {
        *ppv = static_cast<IKsPropertySet*>(this);
        AddRef();
        return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) VirtualCamPin::AddRef() { return m_filter->AddRef(); }
STDMETHODIMP_(ULONG) VirtualCamPin::Release() { return m_filter->Release(); }

HRESULT VirtualCamPin::negotiateAndCommitPeer(IPin* receivePin, const AM_MEDIA_TYPE* mt,
                                              IMemInputPin** outMemInput, IMemAllocator** outAllocator) {
    *outMemInput = nullptr;
    *outAllocator = nullptr;

    HRESULT hr = receivePin->ReceiveConnection(this, mt);
    if (FAILED(hr))
        return hr;

    IMemInputPin* memInput = nullptr;
    hr = receivePin->QueryInterface(IID_IMemInputPin, reinterpret_cast<void**>(&memInput));
    if (FAILED(hr) || !memInput) {
        receivePin->Disconnect();
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }

    ALLOCATOR_PROPERTIES downstreamReq{};
    memInput->GetAllocatorRequirements(&downstreamReq);

    IMemAllocator* allocator = nullptr;
    hr = memInput->GetAllocator(&allocator);
    if (FAILED(hr) || !allocator) {
        hr = CoCreateInstance(CLSID_MemoryAllocator, nullptr, CLSCTX_INPROC_SERVER,
                              IID_IMemAllocator, reinterpret_cast<void**>(&allocator));
    }
    if (FAILED(hr) || !allocator) {
        memInput->Release();
        receivePin->Disconnect();
        return FAILED(hr) ? hr : E_FAIL;
    }

    ALLOCATOR_PROPERTIES requested{};
    requested.cBuffers = std::max<LONG>(3, downstreamReq.cBuffers);
    requested.cbBuffer = std::max<LONG>(static_cast<LONG>(mt->lSampleSize), downstreamReq.cbBuffer);
    requested.cbAlign = std::max<LONG>(16, downstreamReq.cbAlign);
    requested.cbPrefix = std::max<LONG>(0, downstreamReq.cbPrefix);

    ALLOCATOR_PROPERTIES actual{};
    hr = allocator->SetProperties(&requested, &actual);
    if (SUCCEEDED(hr) && (actual.cBuffers < 1 || actual.cbBuffer < static_cast<LONG>(mt->lSampleSize)))
        hr = VFW_E_BUFFERS_OUTSTANDING;
    if (SUCCEEDED(hr))
        hr = memInput->NotifyAllocator(allocator, FALSE);
    if (FAILED(hr)) {
        allocator->Release();
        memInput->Release();
        receivePin->Disconnect();
        return hr;
    }

    *outMemInput = memInput;
    *outAllocator = allocator;
    return S_OK;
}

STDMETHODIMP VirtualCamPin::Connect(IPin* pReceivePin, const AM_MEDIA_TYPE* pmt) {
    if (!pReceivePin)
        return E_POINTER;
    if (!m_filter->isStopped())
        return VFW_E_NOT_STOPPED;

    VideoPreset preferred{};
    {
        std::lock_guard lock(m_mutex);
        if (m_connectedPin)
            return VFW_E_ALREADY_CONNECTED;
        preferred = m_activePreset;
    }

    std::vector<VideoPreset> candidates;
    if (pmt) {
        VideoPreset requested{};
        if (!isValidYuy2MediaType(pmt, &requested))
            return VFW_E_TYPE_NOT_ACCEPTED;
        candidates.push_back(requested);
    } else {
        candidates.push_back(preferred);
        for (const auto& preset : kPresets) {
            if (preset.width != preferred.width || preset.height != preferred.height
                || preset.avgTimePerFrame != preferred.avgTimePerFrame) {
                candidates.push_back(preset);
            }
        }
    }

    HRESULT lastHr = VFW_E_NO_ACCEPTABLE_TYPES;
    for (const auto& candidate : candidates) {
        auto* mt = allocYuy2MediaType(candidate.width, candidate.height, candidate.avgTimePerFrame);
        if (!mt)
            return E_OUTOFMEMORY;

        IMemInputPin* memInput = nullptr;
        IMemAllocator* allocator = nullptr;
        lastHr = negotiateAndCommitPeer(pReceivePin, mt, &memInput, &allocator);
        if (SUCCEEDED(lastHr)) {
            std::lock_guard lock(m_mutex);
            if (m_connectedPin || !m_filter->isStopped()) {
                allocator->Release();
                memInput->Release();
                pReceivePin->Disconnect();
                freeMediaType(mt);
                return m_connectedPin ? VFW_E_ALREADY_CONNECTED : VFW_E_NOT_STOPPED;
            }
            freeMediaType(m_mediaType);
            m_mediaType = mt;
            m_activePreset = candidate;
            m_connectedPin = pReceivePin;
            m_connectedPin->AddRef();
            m_memInput = memInput;
            m_allocator = allocator;
            return S_OK;
        }
        freeMediaType(mt);
    }
    return lastHr;
}

STDMETHODIMP VirtualCamPin::ReceiveConnection(IPin*, const AM_MEDIA_TYPE*) {
    return VFW_E_INVALID_DIRECTION;
}

void VirtualCamPin::forceDisconnect() {
    IMemAllocator* allocator = nullptr;
    IMemInputPin* memInput = nullptr;
    IPin* connectedPin = nullptr;
    {
        std::lock_guard lock(m_mutex);
        allocator = std::exchange(m_allocator, nullptr);
        memInput = std::exchange(m_memInput, nullptr);
        connectedPin = std::exchange(m_connectedPin, nullptr);
    }
    if (allocator) {
        allocator->Decommit();
        allocator->Release();
    }
    if (memInput)
        memInput->Release();
    if (connectedPin)
        connectedPin->Release();
}

STDMETHODIMP VirtualCamPin::Disconnect() {
    if (!m_filter->isStopped())
        return VFW_E_NOT_STOPPED;

    IMemAllocator* allocator = nullptr;
    IMemInputPin* memInput = nullptr;
    IPin* connectedPin = nullptr;
    {
        std::lock_guard lock(m_mutex);
        if (!m_connectedPin)
            return S_FALSE;
        allocator = std::exchange(m_allocator, nullptr);
        memInput = std::exchange(m_memInput, nullptr);
        connectedPin = std::exchange(m_connectedPin, nullptr);
    }
    if (allocator) {
        allocator->Decommit();
        allocator->Release();
    }
    if (memInput)
        memInput->Release();
    if (connectedPin)
        connectedPin->Release();
    return S_OK;
}

STDMETHODIMP VirtualCamPin::ConnectedTo(IPin** pPin) {
    if (!pPin)
        return E_POINTER;
    std::lock_guard lock(m_mutex);
    *pPin = m_connectedPin;
    if (m_connectedPin)
        m_connectedPin->AddRef();
    return m_connectedPin ? S_OK : VFW_E_NOT_CONNECTED;
}

STDMETHODIMP VirtualCamPin::ConnectionMediaType(AM_MEDIA_TYPE* pmt) {
    if (!pmt)
        return E_POINTER;
    std::lock_guard lock(m_mutex);
    if (!m_connectedPin || !m_mediaType)
        return VFW_E_NOT_CONNECTED;
    return copyMediaType(*pmt, *m_mediaType) ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP VirtualCamPin::QueryPinInfo(PIN_INFO* pInfo) {
    if (!pInfo)
        return E_POINTER;
    pInfo->pFilter = static_cast<IBaseFilter*>(m_filter);
    pInfo->pFilter->AddRef();
    pInfo->dir = PINDIR_OUTPUT;
    wcsncpy_s(pInfo->achName, kPinId, _TRUNCATE);
    return S_OK;
}

STDMETHODIMP VirtualCamPin::QueryDirection(PIN_DIRECTION* pPinDir) {
    if (!pPinDir)
        return E_POINTER;
    *pPinDir = PINDIR_OUTPUT;
    return S_OK;
}

STDMETHODIMP VirtualCamPin::QueryId(LPWSTR* Id) {
    if (!Id)
        return E_POINTER;
    *Id = static_cast<LPWSTR>(CoTaskMemAlloc(sizeof(kPinId)));
    if (!*Id)
        return E_OUTOFMEMORY;
    std::memcpy(*Id, kPinId, sizeof(kPinId));
    return S_OK;
}

STDMETHODIMP VirtualCamPin::QueryAccept(const AM_MEDIA_TYPE* pmt) {
    return isValidYuy2MediaType(pmt) ? S_OK : S_FALSE;
}

STDMETHODIMP VirtualCamPin::EnumMediaTypes(IEnumMediaTypes** ppEnum) {
    if (!ppEnum)
        return E_POINTER;
    *ppEnum = new (std::nothrow) EnumMediaTypes();
    return *ppEnum ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP VirtualCamPin::QueryInternalConnections(IPin**, ULONG*) {
    return E_NOTIMPL;
}

HRESULT VirtualCamPin::reconnectWithPreset(const VideoPreset& preset) {
    if (!m_filter->isStopped())
        return VFW_E_NOT_STOPPED;

    IPin* peer = nullptr;
    VideoPreset oldPreset{};
    {
        std::lock_guard lock(m_mutex);
        peer = m_connectedPin;
        if (peer)
            peer->AddRef();
        oldPreset = m_activePreset;
    }

    auto* newMt = allocYuy2MediaType(preset.width, preset.height, preset.avgTimePerFrame);
    if (!newMt) {
        if (peer)
            peer->Release();
        return E_OUTOFMEMORY;
    }

    if (!peer) {
        std::lock_guard lock(m_mutex);
        freeMediaType(m_mediaType);
        m_mediaType = newMt;
        m_activePreset = preset;
        return S_OK;
    }

    if (peer->QueryAccept(newMt) != S_OK) {
        freeMediaType(newMt);
        peer->Release();
        return VFW_E_INVALIDMEDIATYPE;
    }

    forceDisconnect();
    peer->Disconnect();

    IMemInputPin* memInput = nullptr;
    IMemAllocator* allocator = nullptr;
    HRESULT hr = negotiateAndCommitPeer(peer, newMt, &memInput, &allocator);
    if (SUCCEEDED(hr)) {
        std::lock_guard lock(m_mutex);
        freeMediaType(m_mediaType);
        m_mediaType = newMt;
        m_activePreset = preset;
        m_connectedPin = peer;
        m_memInput = memInput;
        m_allocator = allocator;
        return S_OK;
    }

    freeMediaType(newMt);
    auto* rollbackMt = allocYuy2MediaType(oldPreset.width, oldPreset.height, oldPreset.avgTimePerFrame);
    if (rollbackMt) {
        IMemInputPin* rbInput = nullptr;
        IMemAllocator* rbAlloc = nullptr;
        if (SUCCEEDED(negotiateAndCommitPeer(peer, rollbackMt, &rbInput, &rbAlloc))) {
            std::lock_guard lock(m_mutex);
            freeMediaType(m_mediaType);
            m_mediaType = rollbackMt;
            m_activePreset = oldPreset;
            m_connectedPin = peer;
            m_memInput = rbInput;
            m_allocator = rbAlloc;
            return hr;
        }
        freeMediaType(rollbackMt);
    }
    peer->Release();
    return hr;
}

STDMETHODIMP VirtualCamPin::SetFormat(AM_MEDIA_TYPE* pmt) {
    if (!pmt)
        return E_POINTER;
    if (!m_filter->isStopped())
        return VFW_E_NOT_STOPPED;
    VideoPreset preset{};
    if (!isValidYuy2MediaType(pmt, &preset))
        return VFW_E_INVALIDMEDIATYPE;
    return reconnectWithPreset(preset);
}

STDMETHODIMP VirtualCamPin::GetFormat(AM_MEDIA_TYPE** ppmt) {
    if (!ppmt)
        return E_POINTER;
    std::lock_guard lock(m_mutex);
    if (m_connectedPin && m_mediaType) {
        auto* copy = static_cast<AM_MEDIA_TYPE*>(CoTaskMemAlloc(sizeof(AM_MEDIA_TYPE)));
        if (!copy) {
            *ppmt = nullptr;
            return E_OUTOFMEMORY;
        }
        if (!copyMediaType(*copy, *m_mediaType)) {
            CoTaskMemFree(copy);
            *ppmt = nullptr;
            return E_OUTOFMEMORY;
        }
        *ppmt = copy;
        return S_OK;
    }
    *ppmt = allocYuy2MediaType(m_activePreset.width, m_activePreset.height,
                               m_activePreset.avgTimePerFrame);
    return *ppmt ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP VirtualCamPin::GetNumberOfCapabilities(int* piCount, int* piSize) {
    if (!piCount || !piSize)
        return E_POINTER;
    *piCount = static_cast<int>(kPresets.size());
    *piSize = sizeof(VIDEO_STREAM_CONFIG_CAPS);
    return S_OK;
}

STDMETHODIMP VirtualCamPin::GetStreamCaps(int iIndex, AM_MEDIA_TYPE** ppmt, BYTE* pSCC) {
    if (!ppmt || !pSCC)
        return E_POINTER;
    *ppmt = nullptr;
    if (iIndex < 0 || iIndex >= static_cast<int>(kPresets.size()))
        return S_FALSE;
    const auto& preset = kPresets[static_cast<std::size_t>(iIndex)];
    *ppmt = allocYuy2MediaType(preset.width, preset.height, preset.avgTimePerFrame);
    if (!*ppmt)
        return E_OUTOFMEMORY;

    const std::uint64_t bps =
        (static_cast<std::uint64_t>(preset.width) * static_cast<std::uint64_t>(preset.height)
         * 16ULL * 10000000ULL)
        / static_cast<std::uint64_t>(preset.avgTimePerFrame);

    auto* caps = reinterpret_cast<VIDEO_STREAM_CONFIG_CAPS*>(pSCC);
    std::memset(caps, 0, sizeof(VIDEO_STREAM_CONFIG_CAPS));
    caps->guid = FORMAT_VideoInfo;
    caps->VideoStandard = AnalogVideo_None;
    caps->InputSize = {preset.width, preset.height};
    caps->MinCroppingSize = {preset.width, preset.height};
    caps->MaxCroppingSize = {preset.width, preset.height};
    caps->CropGranularityX = 2;
    caps->CropGranularityY = 2;
    caps->CropAlignX = 2;
    caps->CropAlignY = 2;
    caps->MinOutputSize = {preset.width, preset.height};
    caps->MaxOutputSize = {preset.width, preset.height};
    caps->OutputGranularityX = 2;
    caps->OutputGranularityY = 2;
    caps->MinFrameInterval = preset.avgTimePerFrame;
    caps->MaxFrameInterval = preset.avgTimePerFrame;
    caps->MinBitsPerSecond = static_cast<LONG>(bps);
    caps->MaxBitsPerSecond = static_cast<LONG>(bps);
    return S_OK;
}

STDMETHODIMP VirtualCamPin::Get(REFGUID guidPropSet, DWORD dwPropID, LPVOID, DWORD,
                                LPVOID pPropData, DWORD cbPropData, DWORD* pcbReturned) {
    if (guidPropSet != AMPROPSETID_Pin)
        return E_PROP_SET_UNSUPPORTED;
    if (dwPropID != AMPROPERTY_PIN_CATEGORY)
        return E_PROP_ID_UNSUPPORTED;
    if (pcbReturned)
        *pcbReturned = sizeof(GUID);
    if (!pPropData)
        return pcbReturned ? S_OK : E_POINTER;
    if (cbPropData < sizeof(GUID))
        return HRESULT_FROM_WIN32(ERROR_INSUFFICIENT_BUFFER);
    *static_cast<GUID*>(pPropData) = PIN_CATEGORY_CAPTURE;
    return S_OK;
}

STDMETHODIMP VirtualCamPin::QuerySupported(REFGUID guidPropSet, DWORD dwPropID, DWORD* pTypeSupport) {
    if (guidPropSet != AMPROPSETID_Pin)
        return E_PROP_SET_UNSUPPORTED;
    if (dwPropID != AMPROPERTY_PIN_CATEGORY)
        return E_PROP_ID_UNSUPPORTED;
    if (pTypeSupport)
        *pTypeSupport = KSPROPERTY_SUPPORT_GET;
    return S_OK;
}

HRESULT VirtualCamPin::startStreaming(REFERENCE_TIME startTime) {
    IMemAllocator* allocator = nullptr;
    {
        std::lock_guard lock(m_mutex);
        if (m_worker.joinable())
            return S_OK;
        if (!m_connectedPin || !m_allocator || !m_memInput)
            return S_OK;
        m_streamBaseTime = startTime;
        allocator = m_allocator;
        allocator->AddRef();
    }

    const HRESULT hr = allocator->Commit();
    allocator->Release();
    if (FAILED(hr))
        return hr;

    std::lock_guard lock(m_mutex);
    if (!m_worker.joinable() && m_connectedPin && m_allocator && m_memInput)
        m_worker = std::jthread([this](std::stop_token stop) { workerLoop(stop); });
    return S_OK;
}

void VirtualCamPin::stopStreaming() {
    std::jthread worker;
    IPin* connectedPin = nullptr;
    IMemAllocator* allocator = nullptr;
    {
        std::lock_guard lock(m_mutex);
        worker = std::move(m_worker);
        connectedPin = m_connectedPin;
        allocator = m_allocator;
        if (connectedPin)
            connectedPin->AddRef();
        if (allocator)
            allocator->AddRef();
    }

    if (worker.joinable()) {
        worker.request_stop();
        if (connectedPin)
            connectedPin->BeginFlush();
        if (allocator)
            allocator->Decommit();
        worker.join();
        if (connectedPin)
            connectedPin->EndFlush();
    }

    if (connectedPin)
        connectedPin->Release();
    if (allocator)
        allocator->Release();
}

void VirtualCamPin::workerLoop(std::stop_token stop) {
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool coInitialized = (coHr == S_OK || coHr == S_FALSE);

    rejected::virtualcam::VirtualCamReader reader;
    std::vector<std::uint8_t> scratch(rejected::virtualcam::kMaxSlotBytes);

    VideoPreset preset{};
    IMemAllocator* allocator = nullptr;
    IMemInputPin* memInput = nullptr;
    REFERENCE_TIME streamBaseTime = 0;
    {
        std::lock_guard lock(m_mutex);
        preset = m_activePreset;
        allocator = m_allocator;
        memInput = m_memInput;
        streamBaseTime = m_streamBaseTime;
        if (allocator)
            allocator->AddRef();
        if (memInput)
            memInput->AddRef();
    }

    IReferenceClock* clock = m_filter->refClock();

    if (allocator && memInput) {
        const auto interval = std::chrono::nanoseconds(
            std::max<REFERENCE_TIME>(10000, preset.avgTimePerFrame) * 100LL);
        auto nextTick = std::chrono::steady_clock::now();
        REFERENCE_TIME fallbackStreamTime = 0;
        bool discontinuity = true;

        while (!stop.stop_requested()) {
            IMediaSample* sample = nullptr;
            if (FAILED(allocator->GetBuffer(&sample, nullptr, nullptr, 0)) || !sample)
                break;

            BYTE* sampleBytes = nullptr;
            const std::size_t neededBytes =
                static_cast<std::size_t>(preset.width) * static_cast<std::size_t>(preset.height) * 2U;
            if (SUCCEEDED(sample->GetPointer(&sampleBytes))
                && sampleBytes
                && sample->GetSize() >= static_cast<long>(neededBytes)) {
                int srcW = 0;
                int srcH = 0;
                int srcStride = 0;
                const std::uint64_t nowMs = GetTickCount64();
                if (reader.copyLatestYuy2(scratch.data(), scratch.size(), srcW, srcH, srcStride, nowMs))
                    scaleYuy2Into(scratch.data(), srcW, srcH, srcStride, sampleBytes, preset.width, preset.height);
                else
                    writeStandbyYuy2(sampleBytes, preset.width, preset.height);

                sample->SetActualDataLength(static_cast<long>(neededBytes));
                REFERENCE_TIME startTime = fallbackStreamTime;
                REFERENCE_TIME refNow = 0;
                if (clock && SUCCEEDED(clock->GetTime(&refNow))) {
                    startTime = refNow >= streamBaseTime ? (refNow - streamBaseTime) : 0;
                } else {
                    fallbackStreamTime += preset.avgTimePerFrame;
                }
                REFERENCE_TIME endTime = startTime + preset.avgTimePerFrame;
                sample->SetTime(&startTime, &endTime);
                sample->SetSyncPoint(TRUE);
                sample->SetDiscontinuity(discontinuity ? TRUE : FALSE);
                discontinuity = false;

                const HRESULT recvHr = memInput->Receive(sample);
                if (FAILED(recvHr) || recvHr == S_FALSE) {
                    sample->Release();
                    break;
                }
            }
            sample->Release();

            nextTick += interval;
            const auto now = std::chrono::steady_clock::now();
            if (now < nextTick) {
                std::this_thread::sleep_until(nextTick);
            } else if (now - nextTick > interval * 2) {
                nextTick = now;
                discontinuity = true;
            }
        }
    }

    if (clock)
        clock->Release();
    if (allocator)
        allocator->Release();
    if (memInput)
        memInput->Release();
    if (coInitialized)
        CoUninitialize();
}

EnumPins::EnumPins(VirtualCamFilter* filter, ULONG index) : m_filter(filter), m_index(index) {
    m_filter->AddRef();
    g_dllRefCount.fetch_add(1, std::memory_order_relaxed);
}

EnumPins::~EnumPins() {
    m_filter->Release();
    g_dllRefCount.fetch_sub(1, std::memory_order_relaxed);
}

STDMETHODIMP EnumPins::QueryInterface(REFIID riid, void** ppv) {
    if (!ppv)
        return E_POINTER;
    if (riid == IID_IUnknown || riid == IID_IEnumPins) {
        *ppv = static_cast<IEnumPins*>(this);
        AddRef();
        return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP EnumPins::Next(ULONG cPins, IPin** ppPins, ULONG* pcFetched) {
    if (pcFetched)
        *pcFetched = 0;
    if (!ppPins || (cPins != 1 && !pcFetched))
        return E_POINTER;
    for (ULONG i = 0; i < cPins; ++i)
        ppPins[i] = nullptr;

    ULONG fetched = 0;
    if (cPins > 0 && m_index == 0) {
        ppPins[0] = m_filter->capturePin();
        ppPins[0]->AddRef();
        fetched = 1;
        m_index = 1;
    }
    if (pcFetched)
        *pcFetched = fetched;
    return fetched == cPins ? S_OK : S_FALSE;
}

STDMETHODIMP EnumPins::Skip(ULONG cPins) {
    constexpr ULONG total = 1;
    const ULONG remaining = m_index < total ? (total - m_index) : 0;
    if (cPins <= remaining) {
        m_index += cPins;
        return S_OK;
    }
    m_index = total;
    return S_FALSE;
}

STDMETHODIMP EnumPins::Clone(IEnumPins** ppEnum) {
    if (!ppEnum)
        return E_POINTER;
    *ppEnum = new (std::nothrow) EnumPins(m_filter, m_index);
    return *ppEnum ? S_OK : E_OUTOFMEMORY;
}

class ClassFactory final : public IClassFactory {
public:
    ClassFactory() { g_dllRefCount.fetch_add(1, std::memory_order_relaxed); }
    ~ClassFactory() { g_dllRefCount.fetch_sub(1, std::memory_order_relaxed); }

    STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_IClassFactory) {
            *ppv = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override {
        return static_cast<ULONG>(m_refs.fetch_add(1, std::memory_order_relaxed) + 1);
    }
    STDMETHODIMP_(ULONG) Release() override {
        const LONG left = m_refs.fetch_sub(1, std::memory_order_acq_rel) - 1;
        if (left == 0)
            delete this;
        return static_cast<ULONG>(left);
    }

    STDMETHODIMP CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override {
        if (!ppv)
            return E_POINTER;
        *ppv = nullptr;
        if (pUnkOuter)
            return CLASS_E_NOAGGREGATION;
        auto* filter = new (std::nothrow) VirtualCamFilter();
        if (!filter)
            return E_OUTOFMEMORY;
        const HRESULT hr = filter->QueryInterface(riid, ppv);
        filter->Release();
        return hr;
    }
    STDMETHODIMP LockServer(BOOL fLock) override {
        if (fLock)
            g_dllRefCount.fetch_add(1, std::memory_order_relaxed);
        else
            g_dllRefCount.fetch_sub(1, std::memory_order_relaxed);
        return S_OK;
    }

private:
    std::atomic<LONG> m_refs{1};
};

HRESULT setRegString(HKEY root, const wchar_t* subkey, const wchar_t* name, const wchar_t* value) {
    HKEY key = nullptr;
    const LONG rc = RegCreateKeyExW(root, subkey, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr);
    if (rc != ERROR_SUCCESS)
        return HRESULT_FROM_WIN32(rc);
    const DWORD bytes = static_cast<DWORD>((std::wcslen(value) + 1U) * sizeof(wchar_t));
    const LONG setRc = RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value), bytes);
    RegCloseKey(key);
    return HRESULT_FROM_WIN32(setRc);
}

void removeClsidRegistration() {
    const std::wstring clsidKey = std::wstring(L"CLSID\\") + kClsidStr;
    RegDeleteTreeW(HKEY_CLASSES_ROOT, clsidKey.c_str());
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = hInstance;
        DisableThreadLibraryCalls(hInstance);
    }
    return TRUE;
}

STDAPI DllCanUnloadNow() {
    return g_dllRefCount.load(std::memory_order_acquire) == 0 ? S_OK : S_FALSE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!ppv)
        return E_POINTER;
    *ppv = nullptr;
    if (rclsid != CLSID_REjectedVirtualCam)
        return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory = new (std::nothrow) ClassFactory();
    if (!factory)
        return E_OUTOFMEMORY;
    const HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

STDAPI DllRegisterServer() {
    const std::wstring modulePath = currentModulePath();
    if (modulePath.empty())
        return HRESULT_FROM_WIN32(GetLastError());

    const std::wstring clsidKey = std::wstring(L"CLSID\\") + kClsidStr;
    HRESULT hr = setRegString(HKEY_CLASSES_ROOT, clsidKey.c_str(), nullptr, kFilterName);
    if (FAILED(hr))
        return hr;

    const std::wstring inprocKey = clsidKey + L"\\InprocServer32";
    hr = setRegString(HKEY_CLASSES_ROOT, inprocKey.c_str(), nullptr, modulePath.c_str());
    if (FAILED(hr)) {
        removeClsidRegistration();
        return hr;
    }
    hr = setRegString(HKEY_CLASSES_ROOT, inprocKey.c_str(), L"ThreadingModel", L"Both");
    if (FAILED(hr)) {
        removeClsidRegistration();
        return hr;
    }

    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = (coHr == S_OK || coHr == S_FALSE);
    IFilterMapper2* mapper = nullptr;
    hr = CoCreateInstance(CLSID_FilterMapper2, nullptr, CLSCTX_INPROC_SERVER,
                          IID_IFilterMapper2, reinterpret_cast<void**>(&mapper));
    if (SUCCEEDED(hr) && mapper) {
        const REGPINTYPES pinTypes{&MEDIATYPE_Video, &MEDIASUBTYPE_YUY2};
        const REGFILTERPINS2 pins{
            REG_PINFLAG_B_OUTPUT, 1, 1, &pinTypes, 0, nullptr, &PIN_CATEGORY_CAPTURE
        };
        REGFILTER2 rf2{};
        rf2.dwVersion = 2;
        rf2.dwMerit = MERIT_DO_NOT_USE;
        rf2.cPins2 = 1;
        rf2.rgPins2 = &pins;

        IMoniker* moniker = nullptr;
        hr = mapper->RegisterFilter(CLSID_REjectedVirtualCam, kFilterName, &moniker,
                                    &CLSID_VideoInputDeviceCategory, kFilterName, &rf2);
        if (moniker)
            moniker->Release();
        mapper->Release();
    }
    if (didInit)
        CoUninitialize();
    if (FAILED(hr))
        removeClsidRegistration();
    return hr;
}

STDAPI DllUnregisterServer() {
    HRESULT finalHr = S_OK;
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = (coHr == S_OK || coHr == S_FALSE);
    IFilterMapper2* mapper = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FilterMapper2, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_IFilterMapper2, reinterpret_cast<void**>(&mapper));
    if (SUCCEEDED(hr) && mapper) {
        hr = mapper->UnregisterFilter(&CLSID_VideoInputDeviceCategory, kFilterName,
                                      CLSID_REjectedVirtualCam);
        mapper->Release();
        if (FAILED(hr) && hr != HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) && hr != VFW_E_NOT_FOUND)
            finalHr = hr;
    } else if (FAILED(hr)) {
        finalHr = hr;
    }
    if (didInit)
        CoUninitialize();

    const std::wstring clsidKey = std::wstring(L"CLSID\\") + kClsidStr;
    const LONG rc = RegDeleteTreeW(HKEY_CLASSES_ROOT, clsidKey.c_str());
    if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND && SUCCEEDED(finalHr))
        finalHr = HRESULT_FROM_WIN32(rc);
    return finalHr;
}

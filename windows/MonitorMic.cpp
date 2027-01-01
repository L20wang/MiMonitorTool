#include "pch.h"
#include "MonitorMic.h"
#include "Adb.h"
#include "Util.h"
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <array>

namespace
{
    using namespace GPro;
    using Clock = std::chrono::steady_clock;

    // Ignore muted endpoints and look for active capture clients. Never
    // open a capture stream here: it would count as a client of our own.
    enum class Demand { Missing, Idle, Recording };
    Demand CableDemand()
    {
        winrt::com_ptr<IMMDeviceEnumerator> devices;
        winrt::check_hresult(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
            CLSCTX_INPROC_SERVER, IID_PPV_ARGS(devices.put())));
        winrt::com_ptr<IMMDeviceCollection> list;
        winrt::check_hresult(devices->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, list.put()));
        UINT count = 0;
        winrt::check_hresult(list->GetCount(&count));
        for (UINT i = 0; i < count; ++i)
        {
            winrt::com_ptr<IMMDevice> input;
            winrt::com_ptr<IPropertyStore> props;
            if (FAILED(list->Item(i, input.put())) || FAILED(input->OpenPropertyStore(STGM_READ, props.put()))) continue;
            PROPVARIANT value{};
            if (FAILED(props->GetValue(PKEY_DeviceInterface_FriendlyName, &value))) continue;
            bool matches = value.vt == VT_LPWSTR && value.pwszVal &&
                           _wcsicmp(value.pwszVal, L"VB-Audio Virtual Cable") == 0;
            PropVariantClear(&value);
            if (!matches) continue;
            winrt::com_ptr<IAudioEndpointVolume> volume;
            BOOL muted = TRUE;
            if (FAILED(input->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, volume.put_void())) ||
                FAILED(volume->GetMute(&muted)) || muted) return Demand::Idle;
            winrt::com_ptr<IAudioSessionManager2> manager;
            winrt::check_hresult(input->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, manager.put_void()));
            winrt::com_ptr<IAudioSessionEnumerator> sessions;
            winrt::check_hresult(manager->GetSessionEnumerator(sessions.put()));
            int n = 0;
            winrt::check_hresult(sessions->GetCount(&n));
            for (int j = 0; j < n; ++j)
            {
                winrt::com_ptr<IAudioSessionControl> session;
                AudioSessionState state{};
                if (SUCCEEDED(sessions->GetSession(j, session.put())) &&
                    SUCCEEDED(session->GetState(&state)) && state == AudioSessionStateActive)
                    return Demand::Recording;
            }
            return Demand::Idle;
        }
        return Demand::Missing;
    }

    // Minimal PortAudio v19 ABI, loaded only on demand from the app directory.
    // WDM-KS addresses the cable pin without selecting a Windows speaker.
    struct HostInfo { int version, type; };
    struct DeviceInfo { int version; const char* name; int host, inputs, outputs; };
    struct OutputParams { int device, channels; unsigned long format; double latency; void* info; };
    using Callback = int (*)(const void*, void*, unsigned long, const void*, unsigned long, void*);

    struct Cable
    {
        HMODULE library{};
        void* stream{};
        int (*terminate)(){};
        int (*abortStream)(void*){};
        int (*closeStream)(void*){};
        int (*active)(void*){};
        bool ready{};
        std::mutex lock;
        std::array<int16_t, 19200> buffer{}; // 200 ms max, no audio written to disk
        size_t start{}, size{};
        bool primed{};

        ~Cable()
        {
            if (stream) { abortStream(stream); closeStream(stream); }
            if (ready) terminate();
            if (library) FreeLibrary(library);
        }

        template<class T> T Function(char const* name)
        {
            auto proc = GetProcAddress(library, name);
            if (!proc) throw MicStatus::NoTools;
            return reinterpret_cast<T>(proc);
        }

        static int Render(const void*, void* out, unsigned long frames, const void*, unsigned long, void* ctx)
        {
            auto& self = *static_cast<Cable*>(ctx);
            auto dest = static_cast<int16_t*>(out);
            size_t samples = static_cast<size_t>(frames) * 2;
            std::fill_n(dest, samples, int16_t{});
            std::unique_lock<std::mutex> guard(self.lock, std::try_to_lock);
            if (!guard) return 0;
            if (!self.primed && self.size < 5760) return 0; // 60 ms jitter buffer
            self.primed = self.size >= samples;
            size_t n = std::min(samples, self.size);
            for (size_t i = 0; i < n; ++i) dest[i] = self.buffer[(self.start + i) % self.buffer.size()];
            self.start = (self.start + n) % self.buffer.size();
            self.size -= n;
            return 0;
        }

        void Write(int16_t const* block, size_t count)
        {
            if (active(stream) != 1) throw MicStatus::Failed;
            std::lock_guard<std::mutex> guard(lock);
            if (size + count > buffer.size()) { size = 0; primed = false; }
            for (size_t i = 0; i < count; ++i) buffer[(start + size + i) % buffer.size()] = block[i];
            size += count;
        }

        void Open(std::wstring const& dll)
        {
            library = LoadLibraryExW(dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (!library) throw MicStatus::NoTools;
            terminate = Function<decltype(terminate)>("Pa_Terminate");
            abortStream = Function<decltype(abortStream)>("Pa_AbortStream");
            closeStream = Function<decltype(closeStream)>("Pa_CloseStream");
            active = Function<decltype(active)>("Pa_IsStreamActive");
            if (Function<int(*)()>("Pa_Initialize")() != 0) throw MicStatus::Failed;
            ready = true;
            int count = Function<int(*)()>("Pa_GetDeviceCount")();
            auto device = Function<DeviceInfo const*(*)(int)>("Pa_GetDeviceInfo");
            auto host = Function<HostInfo const*(*)(int)>("Pa_GetHostApiInfo");
            auto open = Function<int(*)(void**, const void*, const OutputParams*, double, unsigned long,
                                        unsigned long, Callback, void*)>("Pa_OpenStream");
            auto play = Function<int(*)(void*)>("Pa_StartStream");
            for (int i = 0; i < count; ++i)
            {
                auto d = device(i);
                if (!d || d->outputs < 2 || !d->name || !strstr(d->name, "(VB-Audio Point)")) continue;
                auto h = host(d->host);
                if (!h || h->type != 11) continue; // paWDMKS
                OutputParams out{ i, 2, 8, 0.04, nullptr }; // paInt16
                void* result = nullptr;
                if (open(&result, nullptr, &out, 48000, 0, 0, Render, this) != 0) continue;
                stream = result;
                if (play(stream) != 0) throw MicStatus::Failed;
                return;
            }
            throw MicStatus::NoCable;
        }
    };

    struct Capture
    {
        std::wstring address, path, port;
        winrt::handle process;
        SOCKET audio{ INVALID_SOCKET };

        ~Capture()
        {
            if (audio != INVALID_SOCKET) closesocket(audio);
            if (process && WaitForSingleObject(process.get(), 800) == WAIT_TIMEOUT)
                TerminateProcess(process.get(), 1);
            if (!port.empty()) Adb::ExecOn(address, { L"forward", L"--remove", L"tcp:" + port }, 2000);
            if (!path.empty()) Adb::ShellOn(address, L"rm -f " + path, 2000);
        }

        void Connect(std::wstring const& server, std::function<bool()> const& wanted)
        {
            auto adb = Adb::Binary();
            if (!adb || !Adb::ConnectTo(address)) throw MicStatus::NoAdb;
            auto model = Adb::ShellOn(address, L"getprop ro.product.model");
            if (!model || model->find(L"MiTV") != 0) throw MicStatus::NoAdb;
            if (!wanted()) return;
            GUID guid{};
            winrt::check_hresult(CoCreateGuid(&guid));
            wchar_t id[9]{};
            swprintf_s(id, L"%08x", static_cast<unsigned>(guid.Data1 & 0x7fffffff));
            path = L"/data/local/tmp/gpro-mic-" + std::wstring(id) + L".jar";
            if (!Adb::PushTo(address, server, path)) throw MicStatus::NoAdb;
            auto result = Adb::ExecOn(address, { L"forward", L"tcp:0", L"localabstract:scrcpy_" + std::wstring(id) });
            if (!result || result->exitCode != 0) throw MicStatus::NoAdb;
            auto number = Util::ParseInt(result->output);
            if (!number || *number <= 0 || *number > 65535) throw MicStatus::NoAdb;
            port = std::to_wstring(*number);
            if (!wanted()) return;
            // address is the normalized IPv4:port explicitly enabled in Settings.
            auto command = L"\"" + *adb + L"\" -s " + address + L" shell CLASSPATH=" + path +
                L" app_process / com.genymobile.scrcpy.Server 5.2 scid=" + id +
                L" tunnel_forward=true video=false audio=true audio_source=mic audio_codec=raw"
                L" control=false raw_stream=true send_dummy_byte=true cleanup=false power_on=false log_level=error";
            STARTUPINFOW si{ sizeof(si) };
            PROCESS_INFORMATION pi{};
            if (!CreateProcessW(adb->c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                nullptr, nullptr, &si, &pi)) throw MicStatus::NoAdb;
            CloseHandle(pi.hThread);
            process.attach(pi.hProcess);
            sockaddr_in endpoint{};
            endpoint.sin_family = AF_INET;
            endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            endpoint.sin_port = htons(static_cast<unsigned short>(*number));
            auto until = Clock::now() + std::chrono::seconds(8);
            while (Clock::now() < until && wanted())
            {
                if (WaitForSingleObject(process.get(), 120) != WAIT_TIMEOUT) throw MicStatus::Failed;
                audio = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
                if (audio == INVALID_SOCKET) throw MicStatus::Failed;
                DWORD ms = 400;
                setsockopt(audio, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&ms), sizeof(ms));
                char dummy;
                if (connect(audio, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)) == 0 &&
                    recv(audio, &dummy, 1, 0) == 1 && dummy == 0) return;
                closesocket(audio);
                audio = INVALID_SOCKET;
            }
            throw MicStatus::Failed;
        }
    };
}

using namespace GPro;

MonitorMic::~MonitorMic()
{
    ++m_ticket;
    m_quit = true;
    if (m_worker.joinable()) m_worker.join();
}

void MonitorMic::Configure(std::wstring const& address, int db)
{
    m_gain = db;
    std::lock_guard<std::mutex> guard(m_lock);
    if (address == m_address) return;
    m_address = address;
    ++m_ticket;
    if (!m_worker.joinable() && !address.empty())
        m_worker = std::thread([this] { Run(); });
}

void MonitorMic::Run()
{
    auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    WSADATA data{};
    if (FAILED(hr) || WSAStartup(MAKEWORD(2, 2), &data))
    {
        if (SUCCEEDED(hr)) CoUninitialize();
        m_status = MicStatus::Failed;
        return;
    }
    while (!m_quit)
    {
        std::wstring address;
        uint64_t ticket;
        {
            std::lock_guard<std::mutex> guard(m_lock);
            address = m_address;
            ticket = m_ticket;
        }
        int delay = 4;
        try
        {
            m_peak = 0;
            if (address.empty()) m_status = MicStatus::Off;
            else
            {
                auto demand = CableDemand();
                if (demand == Demand::Missing) throw MicStatus::NoCable;
                if (demand == Demand::Recording) Stream(address, ticket);
                m_status = MicStatus::Standby;
            }
        }
        catch (MicStatus error) { m_status = error; delay = 40; }
        catch (...) { m_status = MicStatus::Failed; delay = 40; }
        m_peak = 0;
        while (delay-- && !m_quit && ticket == m_ticket) Sleep(100);
    }
    WSACleanup();
    CoUninitialize();
}

void MonitorMic::Stream(std::wstring const& address, uint64_t ticket)
{
    auto dir = Util::JoinPath(Util::ExeDirectory(), L"Mic");
    auto server = Util::JoinPath(dir, L"scrcpy-server-v5.2");
    if (!Util::FileExists(server)) throw MicStatus::NoTools;
    m_status = MicStatus::Connecting;
    Cable cable;
    cable.Open(Util::JoinPath(dir, L"libportaudio64bit.dll"));
    auto wanted = [&] { return !m_quit && ticket == m_ticket && CableDemand() == Demand::Recording; };
    Capture capture;
    capture.address = address;
    capture.Connect(server, wanted);
    if (capture.audio == INVALID_SOCKET || !wanted()) return;
    std::array<int16_t, 1920> block{}; // 20 ms of stereo, 48 kHz
    size_t filled = 0;
    auto checkAt = Clock::now();
    auto lastData = checkAt;
    while (!m_quit && ticket == m_ticket)
    {
        if (Clock::now() >= checkAt)
        {
            if (!wanted()) return;
            checkAt = Clock::now() + std::chrono::milliseconds(350);
        }
        int n = recv(capture.audio, reinterpret_cast<char*>(block.data()) + filled,
                     static_cast<int>(sizeof(block) - filled), 0);
        if (n < 0 && WSAGetLastError() == WSAETIMEDOUT &&
            Clock::now() - lastData < std::chrono::seconds(3)) continue;
        if (n <= 0) throw MicStatus::Failed;
        lastData = Clock::now();
        filled += n;
        if (filled != sizeof(block)) continue;
        filled = 0;
        m_peak = ApplyMicGain(block.data(), block.size(), m_gain);
        cable.Write(block.data(), block.size());
        m_status = MicStatus::Active;
    }
}

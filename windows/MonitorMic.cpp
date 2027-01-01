#include "pch.h"
#include "MonitorMic.h"
#include "Adb.h"
#include "Util.h"
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <array>
#include <wincrypt.h>

#pragma comment(lib, "crypt32.lib")

namespace
{
    using namespace GPro;
    using Clock = std::chrono::steady_clock;

    // Ignore muted endpoints and look for active capture clients. Never
    // open a capture stream here: it would count as a client of our own.
    // Cache the endpoint, but always enumerate current sessions. Rebuild
    // after device invalidation, audio service restart or address changes.
    struct CableMonitor
    {
        winrt::com_ptr<IMMDevice> endpoint;
        winrt::com_ptr<IAudioEndpointVolume> volume;
        winrt::com_ptr<IAudioSessionManager2> manager;

        CableMonitor()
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
                endpoint = std::move(input);
                winrt::check_hresult(endpoint->Activate(__uuidof(IAudioEndpointVolume),
                    CLSCTX_ALL, nullptr, volume.put_void()));
                winrt::check_hresult(endpoint->Activate(__uuidof(IAudioSessionManager2),
                    CLSCTX_ALL, nullptr, manager.put_void()));
                return;
            }
            throw MicStatus::NoCable;
        }

        bool Recording() const
        {
            DWORD deviceState{};
            winrt::check_hresult(endpoint->GetState(&deviceState));
            if (deviceState != DEVICE_STATE_ACTIVE) throw MicStatus::NoCable;
            BOOL muted = TRUE;
            winrt::check_hresult(volume->GetMute(&muted));
            if (muted) return false;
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
                    return true;
            }
            return false;
        }
    };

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
            if (!self.primed && self.size < 2880) return 0; // 30 ms jitter buffer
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

    // One private, non-PTY ADB pipe. No TCP listener or audio device is
    // opened in standby. The remote recorder also has a fail-closed lease.
    struct Capture
    {
        winrt::handle process, input, output;
        std::wstring address, path;

        ~Capture()
        {
            input.close();
            output.close();
            if (process && WaitForSingleObject(process.get(), 500) == WAIT_TIMEOUT)
                TerminateProcess(process.get(), 1);
            if (!path.empty()) Adb::ShellOn(address, L"rm -f " + path, 2000);
        }

        void Send(char command)
        {
            DWORD written{};
            if (!WriteFile(input.get(), &command, 1, &written, nullptr) || written != 1)
                throw MicStatus::NoAdb;
        }

        bool Available(DWORD bytes)
        {
            DWORD count{};
            if (!PeekNamedPipe(output.get(), nullptr, 0, nullptr, &count, nullptr)) throw MicStatus::NoAdb;
            return count >= bytes;
        }

        void Read(char* dst, DWORD length)
        {
            while (length)
            {
                DWORD n{};
                if (!ReadFile(output.get(), dst, length, &n, nullptr) || !n) throw MicStatus::NoAdb;
                dst += n;
                length -= n;
            }
        }

        void Expect(char const* tag)
        {
            char header[4];
            Read(header, 4);
            if (memcmp(header, tag, 4) != 0) throw MicStatus::Failed;
        }

        void Connect(std::wstring const& server, std::function<bool()> const& enabled)
        {
            auto adb = Adb::Binary();
            if (!adb || !Adb::ConnectTo(address)) throw MicStatus::NoAdb;
            auto model = Adb::ShellOn(address, L"getprop ro.product.model");
            if (!model || model->find(L"MiTV") != 0) throw MicStatus::NoAdb;
            if (!enabled()) return;
            GUID guid{};
            winrt::check_hresult(CoCreateGuid(&guid));
            path = L"/data/local/tmp/gpro-mic-" + std::to_wstring(guid.Data1) + L".jar";
            if (!Adb::PushTo(address, server, path)) throw MicStatus::NoAdb;
            if (!enabled()) return;

            SECURITY_ATTRIBUTES security{ sizeof(security), nullptr, TRUE };
            winrt::handle reader, writer;
            if (!CreatePipe(reader.put(), input.put(), &security, 0) ||
                !SetHandleInformation(input.get(), HANDLE_FLAG_INHERIT, 0) ||
                !CreatePipe(output.put(), writer.put(), &security, 65536) ||
                !SetHandleInformation(output.get(), HANDLE_FLAG_INHERIT, 0))
                throw MicStatus::Failed;
            winrt::handle errors{ CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                               &security, OPEN_EXISTING, 0, nullptr) };
            if (!errors) throw MicStatus::Failed;
            STARTUPINFOW si{ sizeof(si) };
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = reader.get();
            si.hStdOutput = writer.get();
            si.hStdError = errors.get();
            PROCESS_INFORMATION pi{};
            auto command = L"\"" + *adb + L"\" -s " + address + L" shell -T CLASSPATH=" + path +
                L" app_process / MonitorMicServer";
            if (!CreateProcessW(adb->c_str(), command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                nullptr, nullptr, &si, &pi)) throw MicStatus::NoAdb;
            CloseHandle(pi.hThread);
            process.attach(pi.hProcess);
            writer.close();
            reader.close();
            auto until = Clock::now() + std::chrono::seconds(6);
            while (!Available(4))
            {
                if (!enabled()) return;
                if (Clock::now() >= until || WaitForSingleObject(process.get(), 10) != WAIT_TIMEOUT)
                    throw MicStatus::NoAdb;
            }
            Expect("RDY1");
            // ART has mapped the dex. Don't leave files behind after a disconnect.
            if (Adb::ShellOn(address, L"rm -f " + path, 2000)) path.clear();
        }

        void Receive(std::array<int16_t, 960>& block)
        {
            Expect("PCM1");
            char payload[2560];
            Read(payload, sizeof(payload));
            DWORD bytes = sizeof(block);
            if (!CryptStringToBinaryA(payload, sizeof(payload), CRYPT_STRING_BASE64 | CRYPT_STRING_STRICT,
                reinterpret_cast<BYTE*>(block.data()), &bytes, nullptr, nullptr) || bytes != sizeof(block))
                throw MicStatus::Failed;
        }

        void WaitForStop()
        {
            auto until = Clock::now() + std::chrono::seconds(1);
            // Discard trailing packets. Do not let a new client hear a previous session.
            while (Clock::now() < until)
            {
                if (!Available(4)) { Sleep(4); continue; }
                char tag[4];
                Read(tag, 4);
                if (memcmp(tag, "END1", 4) == 0) return;
                if (memcmp(tag, "PCM1", 4) != 0) throw MicStatus::Failed;
                while (!Available(2560))
                {
                    if (Clock::now() >= until) throw MicStatus::Failed;
                    Sleep(4);
                }
                char discard[2560];
                Read(discard, sizeof(discard));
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
    if (FAILED(hr))
    {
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
                Stream(address, ticket);
                m_status = MicStatus::Standby;
            }
        }
        catch (MicStatus error) { m_status = error; delay = 40; }
        catch (...) { m_status = MicStatus::Failed; delay = 40; }
        m_peak = 0;
        while (delay-- && !m_quit && ticket == m_ticket) Sleep(100);
    }
    CoUninitialize();
}

void MonitorMic::Stream(std::wstring const& address, uint64_t ticket)
{
    auto dir = Util::ExeDirectory();
    auto server = Util::JoinPath(dir, L"MonitorMicServer.jar");
    auto dll = Util::JoinPath(dir, L"Mic\\libportaudio64bit.dll");
    if (!Util::FileExists(server) || !Util::FileExists(dll)) throw MicStatus::NoTools;
    auto enabled = [&] { return !m_quit && ticket == m_ticket; };
    CableMonitor monitor;
    m_status = MicStatus::Connecting;
    Capture capture;
    capture.address = address;
    capture.Connect(server, enabled);
    while (enabled())
    {
        m_status = MicStatus::Standby;
        if (!monitor.Recording())
        {
            if (WaitForSingleObject(capture.process.get(), 30) != WAIT_TIMEOUT) throw MicStatus::NoAdb;
            continue;
        }
        if (!enabled()) break;
        m_status = MicStatus::Connecting;
        capture.Send('S');
        {
            // Open WDM-KS in parallel with AudioRecord startup. Closing the
            // cable before waiting for END1 also drops any buffered samples.
            Cable cable;
            cable.Open(dll);
            std::array<int16_t, 960> block{};
            auto checkAt = Clock::now();
            auto lastData = checkAt;
            while (enabled())
            {
                auto now = Clock::now();
                if (now >= checkAt)
                {
                    if (!monitor.Recording()) break;
                    capture.Send('+');
                    checkAt = now + std::chrono::milliseconds(100);
                }
                if (!capture.Available(2564))
                {
                    if (now - lastData > std::chrono::seconds(1)) throw MicStatus::Failed;
                    Sleep(3);
                    continue;
                }
                capture.Receive(block);
                lastData = Clock::now();
                m_peak = ApplyMicGain(block.data(), block.size(), m_gain);
                cable.Write(block.data(), block.size());
                m_status = MicStatus::Active;
            }
            capture.Send('X');
        }
        m_peak = 0;
        capture.WaitForStop();
    }
}

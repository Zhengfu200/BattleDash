#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "EmbeddedRelay.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace battledash {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct CloseHandleOnExit {
    void operator()(HANDLE handle) const { CloseHandle(handle); }
};
using Handle = std::unique_ptr<void, CloseHandleOnExit>;

struct RelayProcess {
    Handle job;
    Handle process;
    Handle commands;
    Handle output;
    Clock::time_point deadline;
    EmbeddedRelayStatus status = EmbeddedRelayStatus::Starting;
    std::string log;
};

RelayProcess relay;

bool createPipe(Handle& read, Handle& write, bool inheritRead) {
    SECURITY_ATTRIBUTES inheritable{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readHandle = nullptr;
    HANDLE writeHandle = nullptr;
    if (!CreatePipe(&readHandle, &writeHandle, &inheritable, 0)) return false;
    read.reset(readHandle);
    write.reset(writeHandle);
    return SetHandleInformation(inheritRead ? writeHandle : readHandle, HANDLE_FLAG_INHERIT, 0) != FALSE;
}

// A packaged relay should never load options or modules from a user's Node configuration.
std::wstring relayEnvironment() {
    std::wstring environment;
    auto* entries = GetEnvironmentStringsW();
    if (!entries) return environment;
    for (auto const* entry = entries; *entry;) {
        std::wstring_view const value(entry);
        if (_wcsnicmp(entry, L"NODE_", 5) != 0) {
            environment.append(value);
            environment.push_back(L'\0');
        }
        entry += value.size() + 1;
    }
    FreeEnvironmentStringsW(entries);
    if (environment.empty()) environment.push_back(L'\0');
    environment.push_back(L'\0');
    return environment;
}

} // namespace

EmbeddedRelayStatus startEmbeddedRelay(std::filesystem::path const& resources, std::uint16_t port) {
    if (relay.process && WaitForSingleObject(relay.process.get(), 0) == WAIT_TIMEOUT) {
        if (relay.commands) return EmbeddedRelayStatus::Failed;
        if (Clock::now() < relay.deadline) return EmbeddedRelayStatus::Stopping;
    }
    relay = {};

    auto const executable = resources / L"battledash-relay-node.exe";
    auto const script = resources / L"relay.mjs";
    Handle job(CreateJobObjectW(nullptr, nullptr));
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!job || !SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
        return EmbeddedRelayStatus::Failed;
    }

    Handle childInput, commands, output, childOutput;
    if (!createPipe(childInput, commands, true) || !createPipe(output, childOutput, false)) {
        return EmbeddedRelayStatus::Failed;
    }
    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(nullptr, 2, 0, &bytes);
    if (!bytes) return EmbeddedRelayStatus::Failed;
    std::vector<std::byte> storage(bytes);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(attributes, 2, 0, &bytes)) return EmbeddedRelayStatus::Failed;
    std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, decltype(&DeleteProcThreadAttributeList)>
        deleteAttributes(attributes, &DeleteProcThreadAttributeList);
    HANDLE inherited[] = {childInput.get(), childOutput.get()};
    HANDLE jobs[] = {job.get()};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr) ||
        !UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, jobs, sizeof(jobs), nullptr, nullptr)) {
        return EmbeddedRelayStatus::Failed;
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = childInput.get();
    startup.StartupInfo.hStdOutput = startup.StartupInfo.hStdError = childOutput.get();
    startup.lpAttributeList = attributes;
    PROCESS_INFORMATION child{};
    auto command = L"\"" + executable.native() + L"\" --no-global-search-paths \"" + script.native() +
        L"\" --managed --host 0.0.0.0 --port " + std::to_wstring(port);
    auto environment = relayEnvironment();
    if (environment.empty() || !CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
        environment.data(), resources.c_str(), &startup.StartupInfo, &child)) {
        return EmbeddedRelayStatus::Failed;
    }
    CloseHandle(child.hThread);
    relay.job = std::move(job);
    relay.process.reset(child.hProcess);
    relay.commands = std::move(commands);
    relay.output = std::move(output);
    relay.deadline = Clock::now() + 6s;
    return relay.status;
}

EmbeddedRelayStatus pollEmbeddedRelay() {
    if (!relay.process || !relay.commands) return EmbeddedRelayStatus::Failed;
    std::array<char, 1024> chunk{};
    DWORD available = 0;
    DWORD got = 0;
    if (PeekNamedPipe(relay.output.get(), nullptr, 0, nullptr, &available, nullptr) && available &&
        ReadFile(relay.output.get(), chunk.data(), std::min<DWORD>(available, chunk.size()), &got, nullptr)) {
        relay.log.append(chunk.data(), got);
    }
    if (relay.log.find("BATTLEDASH_RELAY_PORT_UNAVAILABLE\n") != std::string::npos ||
        relay.log.find("BATTLEDASH_RELAY_PORT_UNAVAILABLE\r\n") != std::string::npos) {
        return EmbeddedRelayStatus::PortUnavailable;
    }
    if (WaitForSingleObject(relay.process.get(), 0) != WAIT_TIMEOUT ||
        (relay.status == EmbeddedRelayStatus::Starting && Clock::now() >= relay.deadline)) {
        return EmbeddedRelayStatus::Failed;
    }
    if (relay.log.find("BATTLEDASH_RELAY_READY\n") != std::string::npos ||
        relay.log.find("BATTLEDASH_RELAY_READY\r\n") != std::string::npos) {
        relay.status = EmbeddedRelayStatus::Ready;
        relay.log.clear();
    }
    return relay.status;
}

void stopEmbeddedRelay() {
    if (relay.commands) {
        relay.commands.reset();
        relay.deadline = Clock::now() + 1500ms;
    }
}

} // namespace battledash

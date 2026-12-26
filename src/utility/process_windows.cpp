#include <windows.h>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {
namespace {

std::wstring wide(const std::string& text) {
    const int size =
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::wstring quoted(const std::string& text) {
    std::wstring out = L"\"";
    std::size_t slashes = 0;
    for (const wchar_t letter : wide(text)) {
        if (letter == L'\\') {
            ++slashes;
            continue;
        }
        out.append(letter == L'"' ? slashes * 2 + 1 : slashes, L'\\');
        slashes = 0;
        out += letter;
    }
    out.append(slashes * 2, L'\\');
    return out + L"\"";
}

std::wstring makeEnvironment(const std::map<std::string, std::string>& changes) {
    std::map<std::wstring, std::wstring> values;
    wchar_t* const block = GetEnvironmentStringsW();
    for (const wchar_t* entry = block; *entry != L'\0'; entry += wcslen(entry) + 1) {
        const std::wstring text(entry);
        const std::size_t split = text.find(L'=', 1);
        values[text.substr(0, split)] = text.substr(split + 1);
    }
    FreeEnvironmentStringsW(block);
    for (const auto& [name, value] : changes) {
        values[wide(name)] = wide(value);
    }
    std::wstring out;
    for (const auto& [name, value] : values) {
        out += name + L"=" + value;
        out += L'\0';
    }
    return out + L'\0';
}

std::wstring searchFolders(const std::map<std::string, std::string>& changes) {
    if (const auto changed = changes.find("PATH"); changed != changes.end()) {
        return wide(changed->second);
    }
    std::wstring out(GetEnvironmentVariableW(L"PATH", nullptr, 0), L'\0');
    out.resize(GetEnvironmentVariableW(L"PATH", out.data(), static_cast<DWORD>(out.size())));
    return out;
}

std::wstring programPath(const Command& command) {
    const std::wstring folders = searchFolders(command.environment);
    std::wstring program = wide(command.program);
    if (program.find_first_of(L"/\\:") != std::wstring::npos) {
        program = std::filesystem::absolute(program).wstring();
    } else if (folders.empty()) {
        fail("{} is not installed", command.program);
    }
    const auto search = [&](std::wstring& out) {
        return SearchPathW(folders.empty() ? nullptr : folders.c_str(), program.c_str(), L".exe",
                           static_cast<DWORD>(out.size()), out.data(), nullptr);
    };
    std::wstring out;
    out.resize(search(out));
    const DWORD length = search(out);
    if (length == 0 || length >= out.size()) {
        fail("{} is not installed", command.program);
    }
    out.resize(length);
    return out;
}

HANDLE openLog(const std::filesystem::path& path) {
    SECURITY_ATTRIBUTES inherited{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    const HANDLE log = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherited,
                                   CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) {
        fail("cannot write {}", path.string());
    }
    return log;
}

}  // namespace

struct Process::State {
    PROCESS_INFORMATION info{};
    std::optional<int> code;
};

Process::Process(const Command& command) : state_(std::make_unique<State>()) {
    const std::wstring program = programPath(command);
    std::wstring line = quoted(command.program);
    for (const std::string& argument : command.arguments) {
        line += L" " + quoted(argument);
    }
    std::wstring environment = makeEnvironment(command.environment);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    HANDLE log = INVALID_HANDLE_VALUE;
    if (!command.output.empty()) {
        log = openLog(command.output);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = log;
        startup.hStdError = log;
    }
    const std::wstring folder = command.folder.wstring();
    const BOOL started = CreateProcessW(
        program.c_str(), line.data(), nullptr, nullptr, TRUE, CREATE_UNICODE_ENVIRONMENT,
        environment.data(), folder.empty() ? nullptr : folder.c_str(), &startup, &state_->info);
    if (log != INVALID_HANDLE_VALUE) {
        CloseHandle(log);
    }
    if (started == FALSE) {
        fail("{} cannot start", command.program);
    }
}

Process::~Process() {
    if (state_->info.hProcess != nullptr) {
        stop();
        CloseHandle(state_->info.hThread);
        CloseHandle(state_->info.hProcess);
    }
}

long Process::id() const { return static_cast<long>(state_->info.dwProcessId); }

std::optional<int> Process::exitCode() {
    if (!state_->code && WaitForSingleObject(state_->info.hProcess, 0) == WAIT_OBJECT_0) {
        DWORD code = 0;
        GetExitCodeProcess(state_->info.hProcess, &code);
        state_->code = static_cast<int>(code);
    }
    return state_->code;
}

int Process::wait() {
    WaitForSingleObject(state_->info.hProcess, INFINITE);
    return exitCode().value_or(-1);
}

void Process::stop() {
    if (!exitCode()) {
        TerminateProcess(state_->info.hProcess, 1);
        wait();
    }
}

int run(const Command& command) { return Process(command).wait(); }

void stopChildrenOnExit() {
    static const HANDLE s_job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (s_job == nullptr ||
        SetInformationJobObject(s_job, JobObjectExtendedLimitInformation, &limits,
                                sizeof(limits)) == FALSE ||
        AssignProcessToJobObject(s_job, GetCurrentProcess()) == FALSE) {
        fail("could not set up the job object for child processes");
    }
}

std::filesystem::path programFolder() {
    std::wstring path(MAX_PATH, L'\0');
    DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    while (size == path.size()) {
        path.resize(path.size() * 2);
        size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    }
    path.resize(size);
    return std::filesystem::path(path).parent_path();
}

}  // namespace stagekit

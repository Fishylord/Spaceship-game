#include "base/crash.h"
#include "base/files.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dbghelp.h>

namespace ssg {
namespace {

LONG WINAPI on_crash(EXCEPTION_POINTERS* info) {
    static std::atomic_flag once;
    if (once.test_and_set()) return EXCEPTION_CONTINUE_SEARCH;
    const auto& r = *info->ExceptionRecord;
    std::string what = std::format("crash 0x{:08X}", u32(r.ExceptionCode));
    if (r.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r.NumberParameters >= 2)
        what += std::format(": tried to {} address 0x{:X}", r.ExceptionInformation[0] == 1 ? "write to" : "read", r.ExceptionInformation[1]);
    log_error("{}", what);

    const HANDLE process = GetCurrentProcess(), thread = GetCurrentThread();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(process, nullptr, TRUE);
    CONTEXT context = *info->ContextRecord;
    STACKFRAME64 frame{};
    frame.AddrPC = {context.Rip, 0, AddrModeFlat};
    frame.AddrFrame = {context.Rbp, 0, AddrModeFlat};
    frame.AddrStack = {context.Rsp, 0, AddrModeFlat};
    for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, thread, &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) && frame.AddrPC.Offset; ++i) {
        const DWORD64 at = frame.AddrPC.Offset - (i > 0);  // a return address points after the call
        alignas(SYMBOL_INFO) char room[sizeof(SYMBOL_INFO) + 512]{};
        auto* symbol = reinterpret_cast<SYMBOL_INFO*>(room);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 into = 0;
        DWORD column = 0;
        IMAGEHLP_LINE64 line{sizeof line};
        const bool named = SymFromAddr(process, at, &into, symbol);
        const std::string where = SymGetLineFromAddr64(process, at, &column, &line) ? std::format("  {}:{}", shown_path(line.FileName), line.LineNumber) : "";
        log_error("  at {}{}", named ? symbol->Name : std::format("0x{:X}", at), where);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void install_crash_handler() { SetUnhandledExceptionFilter(on_crash); }

}  // namespace ssg

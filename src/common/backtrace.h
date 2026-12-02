#pragma once

#include "common/hangphase.h"

#ifdef _WIN32

#define WIN32_LEAN_AND_MEAN 1
#include <windows.h>
#include <stdint.h>
// #include <psapi.h>
#include <dbghelp.h>
#include <exception>
#include <io.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#pragma comment(lib, "dbghelp.lib")

// Prints the stack of a thread from a copy of its context (StackWalk64
// changes the record it is given): the crashing thread's own, or the main
// thread's when it hangs (see the hang watch below).
static void print_stack_walk(HANDLE thread, CONTEXT context_record) {
	HANDLE process = GetCurrentProcess();
	static bool symbols = false;
	if (!symbols) {
		symbols = true;
		SymInitialize(process, NULL, TRUE);
		DWORD sym_options = SymGetOptions();
		sym_options |= SYMOPT_LOAD_LINES | SYMOPT_UNDNAME;
		SymSetOptions(sym_options);
	}
	// Initialize stack walking.
	STACKFRAME64 stack_frame;
	memset(&stack_frame, 0, sizeof(stack_frame));
#if defined(_WIN64)
	int machine_type = IMAGE_FILE_MACHINE_AMD64;
	stack_frame.AddrPC.Offset = context_record.Rip;
	stack_frame.AddrFrame.Offset = context_record.Rbp;
	stack_frame.AddrStack.Offset = context_record.Rsp;
#else
	int machine_type = IMAGE_FILE_MACHINE_I386;
	stack_frame.AddrPC.Offset = context_record.Eip;
	stack_frame.AddrFrame.Offset = context_record.Ebp;
	stack_frame.AddrStack.Offset = context_record.Esp;
#endif
	stack_frame.AddrPC.Mode = AddrModeFlat;
	stack_frame.AddrFrame.Mode = AddrModeFlat;
	stack_frame.AddrStack.Mode = AddrModeFlat;

	// fprintf(stderr, "Exception occurred: %i\n", pExceptionInfo->ExceptionRecord->NumberParameters);
	// for (int j = 0; j < pExceptionInfo->ExceptionRecord->NumberParameters; ++j) {
	// 	fprintf(stderr, "0x%I64x ", pExceptionInfo->ExceptionRecord->ExceptionInformation[j]);
	//   fprintf(stderr, "%s\n", typeid((void*)pExceptionInfo->ExceptionRecord->ExceptionInformation[j]).name());
	// }
	// type_info *t = (type_info*)(pExceptionInfo->ExceptionRecord->ExceptionInformation[2] + 0x10000);
	// fprintf(stderr, "%p\n", t);
	// fprintf(stderr, "%s\n", t->name());
	// fprintf(stderr, "%s\n", ((std::exception*)pExceptionInfo->ExceptionRecord->ExceptionInformation[1])->what());
	// fprintf(stderr, "%p\n", dynamic_cast<std::exception*>((void*)pExceptionInfo->ExceptionRecord->ExceptionInformation[1]));
	// fprintf(stderr, "%s\n", ((type_info*)pExceptionInfo->ExceptionRecord->ExceptionInformation[2])->name());
	// fprintf(stderr, "%s\n", ((type_info*)pExceptionInfo->ExceptionRecord->ExceptionInformation[3])->name());
	fprintf(stderr, "Stack trace (most recent call first):\n");

	int i = 1;
	while (i <= 64 && StackWalk64(machine_type,
		GetCurrentProcess(),
		thread,
		&stack_frame,
		&context_record,
		NULL,
		&SymFunctionTableAccess64,
		&SymGetModuleBase64,
		NULL)) {
		DWORD64 modulebase = SymGetModuleBase64(process, stack_frame.AddrPC.Offset);

		fprintf(stderr, "  [%i] ", i);
		i++;

		IMAGEHLP_MODULE64 moduleInfo;
		moduleInfo = {};
		moduleInfo.SizeOfStruct = sizeof(moduleInfo);
		if (::SymGetModuleInfo64(process, modulebase, &moduleInfo)) {
			if (moduleInfo.ImageName) {
				char* basename = moduleInfo.ImageName;
				while (true) {
					char* next = strchr(basename, '\\');
					if (next) {
						basename = next + 1;
					} else {
						break;
					}
				}
				fprintf(stderr, "%s", basename);
			} else if (moduleInfo.ModuleName) {
				fprintf(stderr, "%s", moduleInfo.ModuleName);
			} else {
				fprintf(stderr, "???");
			}
		} else {
			fprintf(stderr, "???");
		}

		fprintf(stderr, " ! ");

		char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME * sizeof(TCHAR)];
		PSYMBOL_INFO symbol = (PSYMBOL_INFO)buffer;
		symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
		symbol->MaxNameLen = MAX_SYM_NAME;

		DWORD64 displacement = 0;
		if (SymFromAddr(process, (DWORD64)stack_frame.AddrPC.Offset, &displacement, symbol)) {
			fprintf(stderr, "%s ", symbol->Name);

			IMAGEHLP_LINE64 lineInfo;
			lineInfo = {};
			lineInfo.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

			DWORD linedisplacement = 0;
			if (::SymGetLineFromAddr64(process, (DWORD64)stack_frame.AddrPC.Offset, &linedisplacement, &lineInfo)) {
				char* basename = lineInfo.FileName;
				while (true) {
					char* next = strchr(basename, '\\');
					if (next) {
						basename = next + 1;
					} else {
						break;
					}
				}
				fprintf(stderr, "in %s at line %i", basename, lineInfo.LineNumber);
			} else {
				fprintf(stderr, "+ 0x%I64x", displacement);
			}
		} else {
			fprintf(stderr, "0x%I64x", stack_frame.AddrPC.Offset);
		}
		fprintf(stderr, "\n");
	}
}

// ---- Crash reports on Windows that survive a damaged heap (2026-11-29) ----
// A player's crash (Reliability Monitor: access violation c0000005 inside
// ntdll.dll, so most likely in the heap's own code, after something wrote
// over its records) left nothing in the log: the report above was printed
// by the crashing thread through the C library and the symbol loader, both
// of which use the same heap, and it died with it. Now:
// - a reporter thread, started at launch and waiting, does the work while
//   the crashing thread waits for it; it first writes a minidump,
//   zeetures-crash.dmp in the user folder (the crashed program's threads,
//   stacks and modules; read with the build's Zeetures.pdb), then the stack
//   into the log, each step on its own so one failing leaves the others;
// - heap corruption the system itself notices (c0000374, which never reaches
//   the unhandled-exception filter) is caught by a vectored handler;
// - aborts end the program through the same report instead of silently: an
//   uncaught C++ exception (std::terminate, with its message), abort(), and
//   the C library's invalid-parameter and pure-call errors;
// - the main thread keeps 64 KB of stack in reserve for a stack overflow;
// - the filter is put back once a second if anything (a driver, a library)
//   replaces it, and that is logged once.
static LONG WINAPI CrashFilter(PEXCEPTION_POINTERS ep);

namespace crashreport {
static std::wstring s_dumpPath; // (empty: no dump)
static HANDLE s_errHandle = INVALID_HANDLE_VALUE; // stderr's own file, for writing without the C library
static HANDLE s_wake = nullptr, s_done = nullptr;
static DWORD s_reporterId = 0;
static volatile LONG s_claimed = 0;
static PEXCEPTION_POINTERS s_ep = nullptr;
static DWORD s_threadId = 0;
static const char* s_what = "";

// a line to the log through the operating system only (no C library, no heap)
static void raw(const char* text) {
	if (s_errHandle == INVALID_HANDLE_VALUE)
		return;
	DWORD n = 0;
	WriteFile(s_errHandle, text, (DWORD)strlen(text), &n, nullptr);
}

static void report() {
	char line[512];
	_snprintf_s(line, sizeof(line), _TRUNCATE, "\n* CRASH: %s (code 0x%08lx at %p)\n", s_what,
		s_ep ? s_ep->ExceptionRecord->ExceptionCode : 0ul, s_ep ? s_ep->ExceptionRecord->ExceptionAddress : nullptr);
	raw(line);
	if (!s_dumpPath.empty()) {
		HANDLE f = CreateFileW(s_dumpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (f != INVALID_HANDLE_VALUE) {
			MINIDUMP_EXCEPTION_INFORMATION mei;
			mei.ThreadId = s_threadId;
			mei.ExceptionPointers = s_ep;
			mei.ClientPointers = FALSE;
			BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f,
				(MINIDUMP_TYPE)(MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory | MiniDumpWithUnloadedModules),
				s_ep ? &mei : nullptr, nullptr, nullptr);
			CloseHandle(f);
			raw(ok ? "* CRASH: a crash report was saved as zeetures-crash.dmp beside this log; please send it with the log\n"
				   : "* CRASH: the crash report (zeetures-crash.dmp) could not be written\n");
		}
	}
	char phase[256];
	hangphase::describe(phase, sizeof(phase));
	raw(phase + 8); // ("the main loop was in: ...")
	if (s_ep) {
		HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, s_threadId);
		print_stack_walk(thread ? thread : GetCurrentThread(), *s_ep->ContextRecord);
		if (thread)
			CloseHandle(thread);
	}
	fflush(stderr);
	fflush(stdout);
}

static DWORD WINAPI reporter(LPVOID) {
	WaitForSingleObject(s_wake, INFINITE);
	report();
	SetEvent(s_done);
	return 0;
}

// called by the thread that crashed: the reporter does the work while it
// waits (at most 20 s; then the system's own crash handling goes on)
static void crashed(PEXCEPTION_POINTERS ep, const char* what) {
	if (InterlockedExchange(&s_claimed, 1) != 0)
		return; // (one report: a second crash while reporting just ends)
	s_ep = ep;
	s_threadId = GetCurrentThreadId();
	s_what = what;
	if (s_wake && GetCurrentThreadId() != s_reporterId) {
		SetEvent(s_wake);
		WaitForSingleObject(s_done, 20000);
	} else {
		report(); // (no reporter, or it crashed itself)
	}
}

// an abort, an uncaught exception or a bad C library call, reported as a
// crash at the place it happened
static void crashedHere(const char* what) {
	static CONTEXT context;
	static EXCEPTION_RECORD record;
	RtlCaptureContext(&context);
	memset(&record, 0, sizeof(record));
	record.ExceptionCode = 0xE0000ABE; // (ours: "aborted")
#if defined(_WIN64)
	record.ExceptionAddress = (PVOID)(uintptr_t)context.Rip;
#else
	record.ExceptionAddress = (PVOID)(uintptr_t)context.Eip;
#endif
	static EXCEPTION_POINTERS ep;
	ep.ExceptionRecord = &record;
	ep.ContextRecord = &context;
	crashed(&ep, what);
}

static void onAbort(int) {
	crashedHere("the program aborted");
	// (abort goes on to end the program, exit code 3)
}

static void onTerminate() {
	// the uncaught exception's message, if it is still to be had
	try {
		if (std::exception_ptr e = std::current_exception())
			std::rethrow_exception(e);
		fprintf(stderr, "\n* CRASH: std::terminate called without an exception\n");
	} catch (const std::exception& e) {
		fprintf(stderr, "\n* CRASH: an exception nothing caught: %s\n", e.what());
	} catch (...) {
		fprintf(stderr, "\n* CRASH: an exception nothing caught (not a std::exception)\n");
	}
	fflush(stderr);
	crashedHere("an exception nothing caught (std::terminate)");
	_exit(3);
}

static void onInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
	crashedHere("the C library was given a bad value (invalid parameter)");
	_exit(3);
}

static void onPurecall() {
	crashedHere("a pure virtual function was called (an object used after it was destroyed?)");
	_exit(3);
}

static LONG WINAPI onVectored(PEXCEPTION_POINTERS ep) {
	// only heap corruption, which the system ends the program for without
	// calling the unhandled-exception filter; everything else goes on as usual
	if (ep->ExceptionRecord->ExceptionCode == 0xC0000374 /* STATUS_HEAP_CORRUPTION */)
		crashed(ep, "the heap was found damaged (heap corruption)");
	return EXCEPTION_CONTINUE_SEARCH;
}

static void install(const std::wstring& dumpPath) {
	s_dumpPath = dumpPath;
	intptr_t h = _get_osfhandle(_fileno(stderr));
	s_errHandle = h == -1 || h == -2 ? INVALID_HANDLE_VALUE : (HANDLE)h;
	s_wake = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	s_done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	if (s_wake && s_done) {
		HANDLE t = CreateThread(nullptr, 1024 * 1024, reporter, nullptr, 0, &s_reporterId);
		if (t)
			CloseHandle(t);
		else
			s_wake = nullptr;
	}
	ULONG reserve = 64 * 1024;
	SetThreadStackGuarantee(&reserve);
	AddVectoredExceptionHandler(1, onVectored);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	signal(SIGABRT, onAbort);
	std::set_terminate(onTerminate);
	_set_invalid_parameter_handler(onInvalidParameter);
	_set_purecall_handler(onPurecall);
}

// once a second (from the hang watch): the filter put back if replaced
static void keepFilter() {
	static bool told = false;
	LPTOP_LEVEL_EXCEPTION_FILTER was = SetUnhandledExceptionFilter(CrashFilter);
	if (was != CrashFilter && !told) {
		told = true;
		fprintf(stderr, "* Crash reports: something replaced the crash handler; put back\n");
		fflush(stderr);
	}
}
} // namespace crashreport

static LONG WINAPI CrashFilter(PEXCEPTION_POINTERS ep) {
	crashreport::crashed(ep, ep->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW ? "stack overflow" : "the program crashed");
	return EXCEPTION_CONTINUE_SEARCH;
}

// where the crash report (minidump) is written; call before
// install_backtrace_printer (without it, only the log gets the report)
static std::wstring s_crashDumpPath;
inline void crash_dump_path(const std::wstring& path) {
	s_crashDumpPath = path;
}


// Hang reports on Windows (2026-11-26: a player's game froze "white", the
// system offering to wait or close it, with nothing in the log). As on
// Linux, the main loop beats once a frame; a watcher thread, when no beat
// has come for 8 s, notes what the loop was doing (common/hangphase.h),
// pauses the main thread just long enough to copy its registers, lets it
// go on, and prints its stack from the copy. Again every 20 s while it
// stays stuck. The log is flushed at once, so it survives a forced close.
// (Nothing is printed while the thread is paused: it may hold a lock the
// printing needs.)
#include <atomic>
#include <chrono>
#include <thread>

static std::atomic<unsigned long> s_hang_beats{0};

inline void hang_watch_beat() {
	s_hang_beats.fetch_add(1, std::memory_order_relaxed);
}

static void start_hang_watch() {
	HANDLE main_thread = nullptr;
	if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &main_thread,
			THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0))
		return;
	std::thread([main_thread] {
		unsigned long last = 0;
		auto since = std::chrono::steady_clock::now();
		auto reported = since;
		bool stuck = false;
		while (true) {
			std::this_thread::sleep_for(std::chrono::seconds(1));
			crashreport::keepFilter();
			unsigned long now_beats = s_hang_beats.load(std::memory_order_relaxed);
			auto now = std::chrono::steady_clock::now();
			if (now_beats != last || now_beats == 0) { // moving, or not started yet
				if (stuck) {
					fprintf(stderr, "* HANG: over; frames again after %.0f s\n", std::chrono::duration<double>(now - since).count());
					fflush(stderr);
				}
				last = now_beats;
				since = now;
				stuck = false;
				continue;
			}
			double idle = std::chrono::duration<double>(now - since).count();
			if ((!stuck && idle >= 8) || (stuck && std::chrono::duration<double>(now - reported).count() >= 20)) {
				stuck = true;
				reported = now;
				char phase[256];
				hangphase::describe(phase, sizeof(phase));
				CONTEXT context;
				memset(&context, 0, sizeof(context));
				context.ContextFlags = CONTEXT_FULL;
				bool got = false;
				if (SuspendThread(main_thread) != (DWORD)-1) {
					got = GetThreadContext(main_thread, &context) != 0;
					ResumeThread(main_thread);
				}
				fprintf(stderr, "* HANG: no frame for %.0f s\n%s", idle, phase);
				if (got) {
					fprintf(stderr, "* HANG: the main thread's stack:\n");
					print_stack_walk(main_thread, context);
					fprintf(stderr, "* HANG: end of stack\n");
				}
				fflush(stderr);
				fflush(stdout);
			}
		}
	}).detach();
}

#else // _WIN32

#include <dlfcn.h>
#include <execinfo.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef __GNUG__
#include <cxxabi.h>
#endif

static void print_frames(bool demangle);

static void signalhandler(int) {
	// (ended in 5 s whatever happens: a crash inside the memory allocator left
	// the handler waiting for its lock, and the game frozen instead of closed)
	signal(SIGALRM, SIG_DFL);
	alarm(5);
	print_frames(true);
	exit(1);
}

// Hang reports (2026-11-12: Home froze twice and had to be force-quit, with
// nothing in its log): main loop beats once a frame (hang_watch_beat); a
// watcher thread, when no beat has come for 8 s, signals the main thread
// (SIGUSR2), which prints its own stack to stderr and carries on. Repeated
// every 20 s while it stays stuck, to tell a loop that moves from one that
// doesn't. Names are not demangled (no allocating in the handler); offsets
// are for addr2line.
#include <atomic>
#include <chrono>
#include <pthread.h>
#include <thread>

static std::atomic<unsigned long> s_hang_beats{0};
static pthread_t s_main_thread;

static void hangsignalhandler(int) {
	char phase[256];
	hangphase::describe(phase, sizeof(phase));
	fprintf(stderr, "%s", phase);
	fprintf(stderr, "* HANG: the main loop has not finished a frame for a while; its stack:\n");
	print_frames(false);
	fprintf(stderr, "* HANG: end of stack\n");
}

inline void hang_watch_beat() {
	s_hang_beats.fetch_add(1, std::memory_order_relaxed);
}

static void start_hang_watch() {
	s_main_thread = pthread_self();
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = hangsignalhandler;
	sa.sa_flags = SA_ONSTACK | SA_RESTART;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGUSR2, &sa, nullptr);
	std::thread([] {
		unsigned long last = 0;
		auto since = std::chrono::steady_clock::now();
		auto reported = since;
		bool stuck = false;
		while (true) {
			std::this_thread::sleep_for(std::chrono::seconds(1));
			unsigned long now_beats = s_hang_beats.load(std::memory_order_relaxed);
			auto now = std::chrono::steady_clock::now();
			if (now_beats != last || now_beats == 0) { // moving, or not started yet
				if (stuck)
					fprintf(stderr, "* HANG: over; frames again after %.0f s\n", std::chrono::duration<double>(now - since).count());
				last = now_beats;
				since = now;
				stuck = false;
				continue;
			}
			double idle = std::chrono::duration<double>(now - since).count();
			if ((!stuck && idle >= 8) || (stuck && std::chrono::duration<double>(now - reported).count() >= 20)) {
				fprintf(stderr, "* HANG: no frame for %.0f s\n", idle);
				stuck = true;
				reported = now;
				pthread_kill(s_main_thread, SIGUSR2);
			}
		}
	}).detach();
}

static void print_frames(bool demangle) {
	void* callstack[128];
	int num_frames = backtrace(callstack, 128);
	for (int i = 0; i < num_frames; i++) {
		Dl_info info;
		memset(&info, 0, sizeof(info));
		dladdr(callstack[i], &info);

		// frame number
		fprintf(stderr, "%-3d ", i);

		// filename
		if (info.dli_fname) {
			const char* basename = strrchr(info.dli_fname, '/');
			if (basename) {
				basename++;
			} else {
				basename = info.dli_fname;
			}
			fprintf(stderr, "%-35s ", basename);
		} else {
			fprintf(stderr, "%-35s ", "???");
		}

		// memory address, and its offset in the module (for addr2line)
		fprintf(stderr, "0x%.*" PRIxPTR " ", (int)(sizeof(void*) * 2), (uintptr_t)callstack[i]);
		if (info.dli_fbase)
			fprintf(stderr, "[+0x%" PRIxPTR "] ", (uintptr_t)callstack[i] - (uintptr_t)info.dli_fbase);

		// function name
		if (info.dli_sname) {
#ifdef __GNUG__
			int status = -1;
			char* demangled = demangle ? abi::__cxa_demangle(info.dli_sname, NULL, NULL, &status) : nullptr;
			if (status == 0 && demangled) {
				fprintf(stderr, "%s ", demangled);
				free(demangled);
			} else {
				fprintf(stderr, "%s ", info.dli_sname);
			}
#else
			fprintf(stderr, "%s ", info.dli_sname);
#endif
		} else {
			fprintf(stderr, "0x0 ");
		}

		// offset from function start
		fprintf(stderr, "+ %" PRIuPTR, (uintptr_t)callstack[i] - (uintptr_t)info.dli_saddr);

		// end of frame
		fprintf(stderr, "\n");
	}
}

#endif


void install_backtrace_printer() {
#ifdef _WIN32
	crashreport::install(s_crashDumpPath);
	SetUnhandledExceptionFilter(CrashFilter);
	start_hang_watch();
#else
	// Run the handler on its own stack, so a stack overflow (runaway recursion)
	// still prints a backtrace instead of the process vanishing silently.
	static char altstack[256 * 1024];
	stack_t ss;
	memset(&ss, 0, sizeof(ss));
	ss.ss_sp = altstack;
	ss.ss_size = sizeof(altstack);
	sigaltstack(&ss, nullptr);
	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = signalhandler;
	sa.sa_flags = SA_ONSTACK | SA_RESETHAND;
	sigemptyset(&sa.sa_mask);
	for (int sig : {SIGABRT, SIGBUS, SIGFPE, SIGILL, SIGSEGV, SIGTRAP})
		sigaction(sig, &sa, nullptr);
	start_hang_watch();
#endif
}
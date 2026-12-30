//! Linux 1.0 kernel/ptrace.c equivalent: process tracing registry.
pub const PTRACE_TRACEME: i32 = 0;
pub const PTRACE_PEEKTEXT: i32 = 1;
pub const PTRACE_PEEKDATA: i32 = 2;
pub const PTRACE_POKETEXT: i32 = 4;
pub const PTRACE_CONT: i32 = 7;
pub const PTRACE_ATTACH: i32 = 16;
pub const PTRACE_DETACH: i32 = 17;

const MAX_PROCS: usize = 64;

#[derive(Copy, Clone)]
struct TraceState {
    traced: bool,
    tracer_pid: i32,
    stopped: bool,
}

static mut TRACES: [TraceState; MAX_PROCS] = [TraceState {
    traced: false,
    tracer_pid: -1,
    stopped: false,
}; MAX_PROCS];

#[no_mangle]
pub unsafe extern "C" fn ptrace_attach(tracer_pid: i32, target_pid: i32) -> i32 {
    if target_pid < 0 || target_pid >= MAX_PROCS as i32 || tracer_pid < 0 {
        return -1;
    }
    TRACES[target_pid as usize] = TraceState {
        traced: true,
        tracer_pid,
        stopped: true,
    };
    0
}

#[no_mangle]
pub unsafe extern "C" fn ptrace_detach(target_pid: i32) -> i32 {
    if target_pid < 0 || target_pid >= MAX_PROCS as i32 {
        return -1;
    }
    TRACES[target_pid as usize] = TraceState {
        traced: false,
        tracer_pid: -1,
        stopped: false,
    };
    0
}

#[no_mangle]
pub unsafe extern "C" fn ptrace_is_traced(pid: i32) -> bool {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return false;
    }
    TRACES[pid as usize].traced
}

#[no_mangle]
pub unsafe extern "C" fn ptrace_tracer(pid: i32) -> i32 {
    if pid < 0 || pid >= MAX_PROCS as i32 {
        return -1;
    }
    TRACES[pid as usize].tracer_pid
}

#[no_mangle]
pub unsafe extern "C" fn ptrace_set_stopped(pid: i32, stopped: bool) {
    if pid >= 0 && pid < MAX_PROCS as i32 {
        TRACES[pid as usize].stopped = stopped;
    }
}

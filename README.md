# Priority-Based CPU Task Scheduler Simulator

A C++ simulator that mimics how an OS/RTOS schedules multiple tasks (processes) for
CPU execution based on priority and burst time. Includes both **Preemptive Priority
Scheduling** (backed by a min-heap ready queue) and **Round Robin** scheduling, with
optional simulated context-switch overhead, so the two strategies can be compared
directly on the same workload.

## Features

- **Task model** — each task has an ID, priority, arrival time, and burst time (CPU
  time needed).
- **Preemptive Priority Scheduling** — at every time unit, the scheduler runs the
  highest-priority task that has arrived and isn't finished. A running task is
  preempted the instant a higher-priority task arrives. The ready queue is a real
  `std::priority_queue` (min-heap) keyed on `(priority, arrival time)`.
- **Round Robin Scheduling** — classic circular-queue time-slicing with a
  configurable quantum, plus an optional fixed **context-switch penalty** applied
  every time the CPU hands off to a different task, for realism.
- **Execution timeline / Gantt chart** — a compressed, text-based Gantt chart
  showing which task ran during which time slice (`CS` marks context-switch
  overhead, `IDLE` marks CPU idle time).
- **Metrics** — per-task waiting time and turnaround time, plus averages across
  all tasks.
- **Compare mode** — run both scheduling strategies back-to-back on the identical
  task set to see the trade-offs side by side.

## Build

Requires a C++17-capable compiler (g++, clang++, or MSVC).

```bash
g++ -std=c++17 -O2 -o scheduler scheduler.cpp
```

On Windows (MinGW/g++), this produces `scheduler.exe`; run it with:

```
scheduler
```

On macOS/Linux:

```
./scheduler
```

## Usage

Run the program and follow the prompts:

1. Choose a mode:
   - `1` — Preemptive Priority Scheduling only
   - `2` — Round Robin Scheduling only
   - `3` — Run both and compare
2. Choose a task source:
   - `1` — Use the built-in 5-task demo dataset
   - `2` — Enter your own tasks (ID, priority, arrival time, burst time)
3. If Round Robin is selected, you'll be prompted for:
   - **Time quantum** (max time units a task runs before being cycled)
   - **Context switch overhead** (time units charged per switch; `0` disables it)

### Example session

```
Choose mode: 3
Choose: 1
Time quantum for Round Robin: 2
Context switch overhead per switch (0 for none): 1
```

This runs the demo dataset under both scheduling strategies and prints a Gantt
chart plus a metrics table (waiting time, turnaround time, and averages) for
each.

## Priority convention

**Lower number = higher priority** (priority `0` is the most urgent), which is
the common OS/RTOS convention. If you're adapting this for a course or context
that uses the opposite convention, flip the comparator in `runPreemptivePriority`.

## Known limitations

- The simulator advances **one time unit at a time** rather than jumping between
  events, which is simple and easy to verify but not the most efficient approach
  for very large burst times.
- Context-switch overhead is currently modeled only in Round Robin, not on
  preemptions within the priority scheduler.

## Files

- `scheduler.cpp` — full simulator source (single file, no external dependencies
  beyond the standard library).

## Resume bullet

> Built a Priority-Based CPU Task Scheduler Simulator in C++ implementing
> preemptive priority scheduling with a min-heap ready queue, generating
> execution timelines and computing average waiting/turnaround times.
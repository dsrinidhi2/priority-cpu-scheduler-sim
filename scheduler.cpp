/*
 * Priority-Based CPU Task Scheduler Simulator
 * ---------------------------------------------
 * Simulates OS/RTOS-style CPU scheduling:
 *   1) Preemptive Priority Scheduling (ready queue backed by a min-heap)
 *   2) Round Robin Scheduling (with optional context-switch overhead)
 *
 * Prints a text Gantt chart of the execution timeline and computes
 * per-task + average waiting time and turnaround time.
 *
 * Build:  g++ -std=c++17 -O2 -o scheduler scheduler.cpp
 * Run:    ./scheduler
 */

#include <iostream>
#include <vector>
#include <queue>
#include <iomanip>
#include <string>
#include <limits>
#include <algorithm>

using namespace std;

// ------------------------- Data model -------------------------

struct Task {
    int id;
    int priority;     // lower number = higher priority
    int arrival;
    int burst;
    int remaining;
    int completion  = -1;
    int waiting     = 0;
    int turnaround  = 0;
};

// One slice of the Gantt chart: task ran (or CPU was idle/switching)
// from [start, end) time units.
struct Slice {
    int taskId;   // -1 = idle, -2 = context switch overhead
    int start;
    int end;
};

// ------------------------- Helpers -------------------------

// Collapse a unit-by-unit timeline into contiguous slices for display.
vector<Slice> compress(const vector<int>& unitTimeline) {
    vector<Slice> slices;
    for (int t = 0; t < (int)unitTimeline.size(); ++t) {
        int id = unitTimeline[t];
        if (!slices.empty() && slices.back().taskId == id) {
            slices.back().end = t + 1;
        } else {
            slices.push_back({id, t, t + 1});
        }
    }
    return slices;
}

void printGanttChart(const vector<int>& unitTimeline) {
    vector<Slice> slices = compress(unitTimeline);

    auto label = [](int id) -> string {
        if (id == -1) return "IDLE";
        if (id == -2) return "CS";
        return "T" + to_string(id);
    };

    cout << "\nGantt Chart:\n ";
    for (auto& s : slices) cout << "| " << label(s.taskId) << " ";
    cout << "|\n0";
    for (auto& s : slices) {
        cout << string(max(1, (int)(label(s.taskId).size() + 2) - (int)to_string(s.end).size()), ' ');
        cout << s.end;
    }
    cout << "\n";
}

void printMetricsTable(const vector<Task>& tasks) {
    cout << "\n" << left
         << setw(6)  << "ID"
         << setw(10) << "Priority"
         << setw(9)  << "Arrival"
         << setw(7)  << "Burst"
         << setw(12) << "Completion"
         << setw(10) << "Waiting"
         << setw(12) << "Turnaround" << "\n";
    cout << string(66, '-') << "\n";

    double totalWait = 0, totalTAT = 0;
    for (auto& t : tasks) {
        cout << left
             << setw(6)  << t.id
             << setw(10) << t.priority
             << setw(9)  << t.arrival
             << setw(7)  << t.burst
             << setw(12) << t.completion
             << setw(10) << t.waiting
             << setw(12) << t.turnaround << "\n";
        totalWait += t.waiting;
        totalTAT  += t.turnaround;
    }
    cout << string(66, '-') << "\n";
    cout << fixed << setprecision(2);
    cout << "Average Waiting Time:    " << (totalWait / tasks.size()) << "\n";
    cout << "Average Turnaround Time: " << (totalTAT  / tasks.size()) << "\n";
}

// ------------------------- Preemptive Priority Scheduling -------------------------
// Ready queue is a min-heap keyed on (priority, arrival) so the highest-priority,
// earliest-arrived task is always at the top. Every time unit we compare the
// currently running task against the heap's top and preempt if a better task
// is ready.

vector<int> runPreemptivePriority(vector<Task>& tasks) {
    int n = tasks.size();
    for (auto& t : tasks) t.remaining = t.burst;

    // Sort indices by arrival time so we can "release" tasks into the heap
    // as time advances, without re-scanning the full list each unit.
    vector<int> byArrival(n);
    for (int i = 0; i < n; ++i) byArrival[i] = i;
    sort(byArrival.begin(), byArrival.end(), [&](int a, int b) {
        return tasks[a].arrival < tasks[b].arrival;
    });

    // Min-heap of task indices: better priority first, ties broken by arrival.
    auto cmp = [&](int a, int b) {
        if (tasks[a].priority != tasks[b].priority)
            return tasks[a].priority > tasks[b].priority;      // smaller priority value wins
        return tasks[a].arrival > tasks[b].arrival;             // earlier arrival wins
    };
    priority_queue<int, vector<int>, decltype(cmp)> readyQueue(cmp);

    vector<int> timeline;   // one entry per time unit: task id run, or -1 idle
    int arrivalPtr = 0;
    int currentTask = -1;
    int time = 0;
    int completed = 0;

    while (completed < n) {
        // Release all tasks that have arrived by "time" into the ready queue.
        while (arrivalPtr < n && tasks[byArrival[arrivalPtr]].arrival <= time) {
            readyQueue.push(byArrival[arrivalPtr]);
            ++arrivalPtr;
        }

        // Preempt if the ready queue holds something strictly better than
        // what's currently running.
        if (currentTask != -1 && !readyQueue.empty() &&
            tasks[readyQueue.top()].priority < tasks[currentTask].priority) {
            readyQueue.push(currentTask);
            currentTask = -1;
        }

        if (currentTask == -1) {
            if (!readyQueue.empty()) {
                currentTask = readyQueue.top();
                readyQueue.pop();
            }
        }

        if (currentTask == -1) {
            timeline.push_back(-1);   // CPU idle, nothing has arrived yet
            ++time;
            continue;
        }

        // Run currentTask for exactly one time unit.
        timeline.push_back(tasks[currentTask].id);
        tasks[currentTask].remaining--;
        ++time;

        if (tasks[currentTask].remaining == 0) {
            tasks[currentTask].completion = time;
            tasks[currentTask].turnaround = tasks[currentTask].completion - tasks[currentTask].arrival;
            tasks[currentTask].waiting    = tasks[currentTask].turnaround - tasks[currentTask].burst;
            ++completed;
            currentTask = -1;
        }
    }

    return timeline;
}

// ------------------------- Round Robin Scheduling -------------------------
// Classic circular-queue RR. contextSwitchCost adds a fixed overhead
// (in time units) every time the CPU switches to a different task.

vector<int> runRoundRobin(vector<Task>& tasks, int quantum, int contextSwitchCost) {
    int n = tasks.size();
    for (auto& t : tasks) t.remaining = t.burst;

    vector<int> byArrival(n);
    for (int i = 0; i < n; ++i) byArrival[i] = i;
    sort(byArrival.begin(), byArrival.end(), [&](int a, int b) {
        return tasks[a].arrival < tasks[b].arrival;
    });

    queue<int> readyQueue;
    vector<int> timeline;
    int arrivalPtr = 0;
    int time = 0;
    int completed = 0;
    int lastRun = -1;   // id of the task that ran in the previous slice

    auto releaseArrivals = [&]() {
        while (arrivalPtr < n && tasks[byArrival[arrivalPtr]].arrival <= time) {
            readyQueue.push(byArrival[arrivalPtr]);
            ++arrivalPtr;
        }
    };

    releaseArrivals();

    while (completed < n) {
        if (readyQueue.empty()) {
            timeline.push_back(-1);
            ++time;
            releaseArrivals();
            continue;
        }

        int idx = readyQueue.front();
        readyQueue.pop();

        // Pay context-switch overhead when the CPU changes hands.
        if (contextSwitchCost > 0 && lastRun != -1 && lastRun != tasks[idx].id) {
            for (int c = 0; c < contextSwitchCost; ++c) {
                timeline.push_back(-2);
                ++time;
            }
            releaseArrivals();
        }

        int slice = min(quantum, tasks[idx].remaining);
        for (int s = 0; s < slice; ++s) {
            timeline.push_back(tasks[idx].id);
            tasks[idx].remaining--;
            ++time;
            releaseArrivals();     // a new task may arrive mid-slice
        }
        lastRun = tasks[idx].id;

        if (tasks[idx].remaining == 0) {
            tasks[idx].completion = time;
            tasks[idx].turnaround = tasks[idx].completion - tasks[idx].arrival;
            tasks[idx].waiting    = tasks[idx].turnaround - tasks[idx].burst;
            ++completed;
        } else {
            readyQueue.push(idx);  // still has work left, back of the line
        }
    }

    return timeline;
}

// ------------------------- Input handling -------------------------

vector<Task> readTasksFromUser() {
    int n;
    cout << "Number of tasks: ";
    cin >> n;
    vector<Task> tasks(n);
    for (int i = 0; i < n; ++i) {
        cout << "\nTask " << (i + 1) << ":\n";
        cout << "  ID (unique int): ";
        cin >> tasks[i].id;
        cout << "  Priority (lower = higher priority): ";
        cin >> tasks[i].priority;
        cout << "  Arrival time: ";
        cin >> tasks[i].arrival;
        cout << "  Burst time: ";
        cin >> tasks[i].burst;
        tasks[i].remaining = tasks[i].burst;
    }
    return tasks;
}

vector<Task> demoTasks() {
    // id, priority, arrival, burst
    return {
        {1, 2, 0, 5},
        {2, 1, 1, 3},
        {3, 3, 2, 8},
        {4, 0, 4, 2},   // highest priority, arrives late -> should preempt everything
        {5, 2, 6, 4},
    };
}

// ------------------------- Main / Menu -------------------------

int main() {
    cout << "=== Priority-Based CPU Task Scheduler Simulator ===\n\n";
    cout << "1. Preemptive Priority Scheduling\n";
    cout << "2. Round Robin Scheduling\n";
    cout << "3. Compare Both (same task set)\n";
    cout << "Choose mode: ";
    int mode;
    cin >> mode;

    cout << "\nUse demo dataset (5 tasks) or enter your own?\n";
    cout << "1. Demo dataset\n2. Enter my own\n";
    cout << "Choose: ";
    int src;
    cin >> src;

    vector<Task> baseTasks = (src == 2) ? readTasksFromUser() : demoTasks();

    if (src != 2) {
        cout << "\nUsing demo dataset:\n";
        cout << left << setw(6) << "ID" << setw(10) << "Priority"
             << setw(9) << "Arrival" << setw(7) << "Burst" << "\n";
        for (auto& t : baseTasks)
            cout << left << setw(6) << t.id << setw(10) << t.priority
                 << setw(9) << t.arrival << setw(7) << t.burst << "\n";
    }

    if (mode == 1 || mode == 3) {
        vector<Task> tasks = baseTasks;
        vector<int> timeline = runPreemptivePriority(tasks);
        cout << "\n\n--- Preemptive Priority Scheduling ---\n";
        printGanttChart(timeline);
        printMetricsTable(tasks);
    }

    if (mode == 2 || mode == 3) {
        int quantum, csCost;
        cout << "\nTime quantum for Round Robin: ";
        cin >> quantum;
        cout << "Context switch overhead per switch (0 for none): ";
        cin >> csCost;

        vector<Task> tasks = baseTasks;
        vector<int> timeline = runRoundRobin(tasks, quantum, csCost);
        cout << "\n\n--- Round Robin Scheduling (quantum=" << quantum
             << ", context switch=" << csCost << ") ---\n";
        printGanttChart(timeline);
        printMetricsTable(tasks);
    }

    return 0;
}
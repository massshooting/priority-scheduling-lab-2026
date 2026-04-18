// ============================================================================
// 实验二：动态优先级处理器调度模拟
//
// 实验在做什么：
//   用程序“假装”一个 CPU，按优先数从大到小将就绪进程排成队列；
//   每次只让队首进程运行 1 个单位时间（不真跑指令，只改 PCB 里的数字）：
//     优先数 -1，剩余需要运行时间 -1，该进程已占用 CPU 时间 +1。
//   若还没运行完，按新的优先数重新插回就绪队列；若运行完了，标为结束并出队。
//   反复直到没有就绪进程为止，最后打印周转时间、等待时间。
//
// 全局变量 g_head：就绪队列队首指针（谁优先数大、谁在队首附近）。
// ============================================================================

#include <cstdio>
#include <cstring>

namespace {

constexpr int kN = 5;

// ---------------------------------------------------------------------------
// 题目里写死的五组数据：进程名、要求运行时间 need、初始优先数 priority
// （与实验书样例一致；要换数据只改这个表即可）
// ---------------------------------------------------------------------------
struct ProblemRow {
    const char* name;
    int need;
    int priority;
};

constexpr ProblemRow kProblem[kN] = {
    {"P1", 2, 1},
    {"P2", 3, 5},
    {"P3", 1, 3},
    {"P4", 2, 4},
    {"P5", 4, 2},
};

// 打印英文状态时用（与实验书输出风格一致）
enum class ProcState { kReady, kWorking, kFinish };

// ---------------------------------------------------------------------------
// PCB：进程控制块。题目要求：进程名、指针、要求运行时间、优先数、状态。
// 这里用链表指针 next 表示“就绪队列里的下一个 PCB”。
// 额外字段：cpu 已运行时间；initial_need 初始总时间（算等待时间用）；
//           finish_time 在第几拍全局时间跑完（算周转时间用）。
// ---------------------------------------------------------------------------
struct PCB {
    char name[8];   // 进程名，如 "P1"
    PCB* next;       // 就绪队列中指向下一个 PCB；不在队列里时一般为 nullptr
    int need;        // 还剩多少单位时间要跑（每跑一拍减 1，到 0 表示结束）
    int priority;    // 优先数：越大越先被调度；每跑一拍减 1（动态优先级）
    int cpu;         // 已经跑了几拍（累计占用 CPU 时间）
    int initial_need;// 一开始题目给的总需要运行时间（burst），算 WaitingTime 用
    int finish_time; // 全局第几拍跑完的；-1 表示还没结束
};

// 五个进程的 PCB 实体放在数组里，队列只通过 next 指针把它们串起来
PCB g_pool[kN];
PCB* g_head = nullptr;  // 就绪队列队首：优先数最大的在队首（插入时保证）

// 判断某个 PCB 当前是不是在就绪队列链表里（用来决定打印 ready 还是别的）
bool InReadyQueue(const PCB* p) {
    for (PCB* q = g_head; q; q = q->next) {
        if (q == p) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// InsertReady：把进程 p 按优先数插入就绪队列（从大到小）
//   规则：优先数高的更靠队首；若多人优先数相同，新插入的排在“同优先数
//   那一段”的末尾（后到的排在同优先级的最后面），避免插队乱序。
// ---------------------------------------------------------------------------
void InsertReady(PCB* p) {
    p->next = nullptr;
    // 空队，或 p 比当前队首还“更优先”，直接插到最前面
    if (!g_head || p->priority > g_head->priority) {
        p->next = g_head;
        g_head = p;
        return;
    }
    // 从头往后找：一直走到“下一个优先数严格小于 p”的位置之前
    // cur->next->priority >= p->priority 时说明还在同档或更高档，继续往后
    PCB* cur = g_head;
    while (cur->next && cur->next->priority >= p->priority) {
        cur = cur->next;
    }
    // 插在 cur 后面：保证降序，且同优先数在段尾
    p->next = cur->next;
    cur->next = p;
}

// ---------------------------------------------------------------------------
// PopHead：从就绪队列取出队首（本次要运行 1 拍的进程），链表里摘掉它
// ---------------------------------------------------------------------------
PCB* PopHead() {
    if (!g_head) return nullptr;
    PCB* p = g_head;
    g_head = g_head->next;
    p->next = nullptr;
    return p;
}

// ---------------------------------------------------------------------------
// BuildInitialQueue：五个 PCB 全部按当前 priority 插入，形成初始就绪队列
// ---------------------------------------------------------------------------
void BuildInitialQueue() {
    g_head = nullptr;
    for (int i = 0; i < kN; ++i) {
        InsertReady(&g_pool[i]);
    }
}

const char* StateStr(ProcState s) {
    switch (s) {
        case ProcState::kReady: return "ready";
        case ProcState::kWorking: return "working";
        case ProcState::kFinish: return "finish";
    }
    return "ready";
}

// ---------------------------------------------------------------------------
// PrintTable：打印某一时刻的“快照”（用于 CPUTIME:0 初始状态）
//   global_cpu：打印标题里的全局节拍编号（第几拍）
//   规则：need==0 的进程视为已结束 finish；否则若在就绪队列里则 ready；
//         若不在队列里且 need>0，理论上可能是正在打印的边界情况，这里标 working
//         （初始时全在队列里，所以全是 ready）
// ---------------------------------------------------------------------------
void PrintTable(int global_cpu) {
    std::printf("CPUTIME:%d \n", global_cpu);
    std::printf("NAME CPUTIME NEEDTIME PRIORITY STATE \n");
    for (int i = 0; i < kN; ++i) {
        PCB& p = g_pool[i];
        ProcState st;
        if (p.need == 0) {
            st = ProcState::kFinish;
        } else {
            st = InReadyQueue(&p) ? ProcState::kReady : ProcState::kWorking;
        }
        std::printf(" %-4s %-7d %-8d %-8d %s \n", p.name, p.cpu, p.need, p.priority,
                    StateStr(st));
    }
}

// ---------------------------------------------------------------------------
// PrintTableAfterRun：某一拍“模拟运行”已经执行完之后打印
//   runner：本拍刚跑过的那个进程（打印为 working，除非它已经 need==0 则 finish）
//   其余 need>0 且不是 runner 的：ready（表示在就绪队列里排队）
//   已结束的进程：一律 finish
// ---------------------------------------------------------------------------
void PrintTableAfterRun(int global_cpu, PCB* runner) {
    std::printf("CPUTIME:%d \n", global_cpu);
    std::printf("NAME CPUTIME NEEDTIME PRIORITY STATE \n");
    for (int i = 0; i < kN; ++i) {
        PCB& p = g_pool[i];
        ProcState st;
        if (p.need == 0) {
            st = ProcState::kFinish;
        } else if (&p == runner) {
            st = ProcState::kWorking;
        } else {
            st = ProcState::kReady;
        }
        std::printf(" %-4s %-7d %-8d %-8d %s \n", p.name, p.cpu, p.need, p.priority,
                    StateStr(st));
    }
}

}  // namespace

int main() {
    // ---------- 第 1 步：按题目数据初始化五个 PCB ----------
    // 先打印与实验书一致的“输入”提示，并把五组数回显出来（方便写报告对照）
    std::printf("INPUT NAME , NEEDTIME AND PRIORITY \n");
    int sum_pri = 0;
    for (int i = 0; i < kN; ++i) {
        const ProblemRow& row = kProblem[i];
        std::printf("%s %d %d \n", row.name, row.need, row.priority);

        PCB& p = g_pool[i];
        std::memset(p.name, 0, sizeof(p.name));
        const size_t len = std::strlen(row.name);
        if (len < sizeof(p.name)) {
            std::memcpy(p.name, row.name, len + 1);  // 拷贝进程名（含结尾 '\0'）
        }
        p.need = row.need;           // 剩余要运行的时间
        p.priority = row.priority; // 当前优先数
        p.next = nullptr;
        p.cpu = 0;                   // 还没上过 CPU
        p.initial_need = p.need;   // 记下初始总时间，后面算 WaitingTime
        p.finish_time = -1;        // 尚未结束
        sum_pri += p.priority;     // 累加初始优先数（实验书有一行 OUTPUT OF PRIORITY）
    }

    // ---------- 第 2 步：打印所有进程初始优先数之和 ----------
    std::printf("OUTPUT OF PRIORITY:\n");
    std::printf("%d\n", sum_pri);

    // ---------- 第 3 步：按优先数把五个进程连成就绪队列 ----------
    BuildInitialQueue();

    // ---------- 第 4 步：打印 CPUTIME:0，即调度开始前的初始快照 ----------
    int global_cpu = 0;  // 全局节拍：每调度并模拟运行 1 次，加 1
    PrintTable(global_cpu);

    // ---------- 第 5 步：主循环——只要就绪队列非空，就反复调度 ----------
    while (g_head) {
        // 5.1 选出队首，作为本拍占用 CPU 的进程（已从就绪队列摘下）
        PCB* cur = PopHead();

        // 5.2 模拟“运行 1 个单位时间”：只改 PCB 里的计数，不真执行进程代码
        cur->cpu += 1;        // 该进程累计已运行时间 +1
        cur->priority -= 1; // 动态优先级：每运行一次优先数 -1
        cur->need -= 1;     // 还剩多少时间要跑 -1

        // 5.3 全局时间走一拍，并打印本拍结束后的各进程状态表
        global_cpu += 1;
        PrintTableAfterRun(global_cpu, cur);

        // 5.4 若还没跑完：重新按优先数插回就绪队列；否则标记完成时刻，不再入队
        if (cur->need > 0) {
            InsertReady(cur);
        } else {
            cur->finish_time = global_cpu;  // 记录在第几拍跑完（用于周转时间）
        }
    }

    // ---------- 第 6 步：全部进程结束后，打印周转时间与等待时间 ----------
    // RoundTime（周转时间）：这里到达时刻视为 0，故 = finish_time（完成时刻）
    // WaitingTime（等待时间）= 周转时间 - 初始要求运行时间（排队等待的总和）
    std::printf("NAME RoundTime WaitingTime \n");
    for (int i = 0; i < kN; ++i) {
        PCB& p = g_pool[i];
        const int round_time = p.finish_time;
        const int waiting = round_time - p.initial_need;
        std::printf("%s %d %d \n", p.name, round_time, waiting);
    }

    return 0;
}

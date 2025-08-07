#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h> 
#include <fcntl.h> 

// 用于统计
typedef struct {
    char name[256];
    double total_time;
} SyscallStat;

#define MAX_SYSCALLS 512
SyscallStat syscall_stats[MAX_SYSCALLS];
int stat_count = 0;

int compare_stats(const void *a, const void *b) {
    const SyscallStat *stat_a = (const SyscallStat *)a;
    const SyscallStat *stat_b = (const SyscallStat *)b;
    if (stat_a->total_time < stat_b->total_time) return 1;
    if (stat_a->total_time > stat_b->total_time) return -1;
    return 0;
}

// 声明外部全局变量 environ，它包含了所有的环境变量
extern char **environ;

int main(int argc, char *argv[]) {
    // 检查用户是否提供了需要追踪的命令, 避免程序在没有参数时出错
    if (argc < 2) {
        fprintf(stderr, "Usage: %s COMMAND [ARG]...\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // 创建管道
    int fd[2];  
    if (pipe(fd) == -1)  
    {  
        perror("pipe error");  
        exit(EXIT_FAILURE);
    }  

    // 创建子进程
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork error");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        // 子进程部分

        // 将strace输出导入管道
        close(fd[0]);
        dup2(fd[1], STDERR_FILENO);
        close(fd[1]);

        // 屏蔽被追踪程序的标准输出 ---
        int dev_null_fd = open("/dev/null", O_WRONLY);
        if(dev_null_fd != -1) {
            dup2(dev_null_fd, STDOUT_FILENO);
            close(dev_null_fd);
        }
    
        char *strace_argv[argc + 2];
        strace_argv[0] = "strace";
        strace_argv[1] = "-T"; // 让 strace 输出每个系统调用的耗时
        for (int i = 1; i < argc; i++) {
            strace_argv[i + 1] = argv[i];
        }
        strace_argv[argc + 1] = NULL;

        // 执行 strace 命令。
        execve("/usr/bin/strace", strace_argv, environ);
        perror("execve error");
        exit(127);

    } else {
        // 父进程部分

        close(fd[1]);
        
        // 使用 fdopen 将文件描述符包装成 FILE* 流
        FILE *pipe_stream = fdopen(fd[0], "r");
        if (pipe_stream == NULL) {
            perror("fdopen");
            exit(EXIT_FAILURE);
        }

        char line_buf[4096];
        // 循环地按行读取 strace 的输出
        while (fgets(line_buf, sizeof(line_buf), pipe_stream) != NULL) {
            char syscall_name[256] = {};
            double time_spent;

            // 从行尾解析出时间
            char *time_str = strrchr(line_buf, '<'); 
            if (time_str != NULL && sscanf(time_str, "<%lf>", &time_spent) == 1) {
                // 从行首解析系统调用名称
                char *paren = strchr(line_buf, '(');
                if (paren != NULL) {
                    *paren = '\0'; 
                    sscanf(line_buf, "%s", syscall_name);

                    // 更新统计数据
                    int found = 0;
                    for (int i = 0; i < stat_count; i++) {
                        if (strcmp(syscall_stats[i].name, syscall_name) == 0) {
                            syscall_stats[i].total_time += time_spent;
                            found = 1;
                            break;
                        }
                    }
                    if (!found && stat_count < MAX_SYSCALLS) {
                        strcpy(syscall_stats[stat_count].name, syscall_name);
                        syscall_stats[stat_count].total_time = time_spent;
                        stat_count++;
                    }
                }
            }

            // 按照总耗时从大到小排序
            qsort(syscall_stats, stat_count, sizeof(SyscallStat), compare_stats);

            // 计算所有系统调用的总时间，用于后续计算百分比
            double total_time_all_syscalls = 0;
            for (int i = 0; i < stat_count; i++) {
                total_time_all_syscalls += syscall_stats[i].total_time;
            }

            printf("\033[2J");   // 清屏
            printf("\033[0;0H"); // 设置光标位置到左上角

            // 遍历并打印所有已追踪的系统调用信息
            for (int i = 0; i < stat_count; i++) {
                double percentage = 0;
                if (total_time_all_syscalls > 1e-9) { // 避免除以零
                    percentage = (syscall_stats[i].total_time / total_time_all_syscalls) * 100.0;
                }
                // 使用你指定的 printf 格式
                printf("name:%-16s\ttime:%.6lf\t%.2lf%%\n", 
                       syscall_stats[i].name, 
                       syscall_stats[i].total_time, 
                       percentage);
            }
            
            fflush(stdout); // 确保所有内容立刻显示在屏幕上

            usleep(40000); // 暂停 40ms
        }
        
        fclose(pipe_stream); 
        wait(NULL);
    }

    return 0;
}

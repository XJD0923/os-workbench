#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <dlfcn.h>

// 将一段C代码字符串编译成一个 .so 共享库文件。
static int compile_to_so(const char *code, char *so_path_out, size_t path_len) {
    // 1. 创建一个唯一的临时源码文件。`mkstemp`会就地修改`src_path`。
    char src_path[] = "/tmp/crepl-src-XXXXXX";
    int src_fd = mkstemp(src_path);
    if (src_fd == -1) {
        perror("创建临时文件失败");
        return -1;
    }

    // 2. 将源码写入临时文件。
    // 使用 fdopen 将文件描述符转为 FILE* 以方便写入文本。
    FILE *src_file = fdopen(src_fd, "w");
    if (!src_file) {
        perror("fdopen 失败");
        close(src_fd);
        unlink(src_path);
        return -1;
    }
    fputs(code, src_file);
    fclose(src_file); // fclose 会自动关闭底层的 src_fd

    // 3. 基于源码文件名，生成 .so 文件的路径。
    snprintf(so_path_out, path_len, "%s.so", src_path);

    // 4. fork一个子进程来执行编译任务。
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork 失败");
        unlink(src_path); // fork失败也需要清理
        return -1;
    }

    // 子进程：执行 gcc
    if (pid == 0) {
        // 将编译器的标准输出和错误输出重定向，保持REPL界面干净。
        int dev_null = open("/dev/null", O_WRONLY);
        if (dev_null != -1) {
            dup2(dev_null, STDOUT_FILENO);
            dup2(dev_null, STDERR_FILENO);
            close(dev_null);
        }

        // 执行gcc。"-x c" 告诉gcc将输入文件视为C代码。
        execlp("gcc", "gcc", "-shared", "-fPIC", "-x", "c", "-o", so_path_out, src_path, NULL);
        
        // 如果 execlp 返回，说明它执行失败了。
        perror("execlp 执行 gcc 失败");
        exit(1);
    } 
    // 父进程：等待编译完成。
    else {
        int status;
        waitpid(pid, &status, 0);

        // 源码文件已经不再需要，立即清理。
        unlink(src_path);

        // 检查编译是否成功。
        if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
            return 0; // 成功
        } else {
            fprintf(stderr, "编译失败。\n");
            // 编译失败，也清理掉可能已生成的、不完整的 .so 文件。
            unlink(so_path_out);
            return -1; // 失败
        }
    }
}

int main(int argc, char *argv[]) {
    static char line[4096];
    static int expr_count = 0;

    while (1) {
        printf("crepl> ");
        fflush(stdout);

        if (!fgets(line, sizeof(line), stdin)) {
            break;
        }
        line[strcspn(line, "\n")] = 0; // 移除换行符

        if (strncmp(line, "int ", 4) == 0) {
            char so_path[256];
            if (compile_to_so(line, so_path, sizeof(so_path)) == 0) {
                // 使用 dlopen 加载编译好的 .so 文件。
                // RTLD_GLOBAL 使得函数符号对后续的加载可见。
                void *handle = dlopen(so_path, RTLD_LAZY | RTLD_GLOBAL);

                // .so 文件已被加载到内存，我们可以立即从文件系统删除它。
                // 因为我们不调用 dlclose，函数定义在进程的生命周期内将一直有效。
                unlink(so_path);

                if (handle) {
                    printf("函数已定义。\n");
                } else {
                    fprintf(stderr, "dlopen 错误: %s\n", dlerror());
                }
            }
        } else if (line[0] != '\0') {
            char wrapper_code[4192];
            char func_name[64];
            // 将表达式包装在一个临时函数中。
            snprintf(func_name, sizeof(func_name), "__expr_wrapper_%d", expr_count++);
            snprintf(wrapper_code, sizeof(wrapper_code), "int %s() { return (%s); }", func_name, line);

            char so_path[256];
            if (compile_to_so(wrapper_code, so_path, sizeof(so_path)) == 0) {
                void *handle = dlopen(so_path, RTLD_LAZY);
                if (handle) {
                    int (*expr_func)();

                    // 使用 dlsym 查找包装函数的地址。
                    *(void **)(&expr_func) = dlsym(handle, func_name);

                    if (expr_func) {
                        printf("= %d\n", expr_func());
                    } else {
                        fprintf(stderr, "dlsym 错误: %s\n", dlerror());
                    }

                    // 表达式求值是一次性的，执行完就关闭并删除。
                    dlclose(handle);
                } else {
                    fprintf(stderr, "加载表达式失败: %s\n", dlerror());
                }
                unlink(so_path);
            }
        }
    }
    printf("\n");
    return 0;
}

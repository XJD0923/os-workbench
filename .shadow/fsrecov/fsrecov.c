#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "fat32.h"

char *mmap_ptr;
char filename[80], SHA[100];


// 将文件输出到指定目录
void output(u32 start_cluster, u32 file_size, const char *output_dir, struct fat32hdr *hdr, u32 *fat_table){
    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s/%s", output_dir, filename);

    int fd = open(full_path, O_CREAT|O_TRUNC|O_RDWR,S_IRWXU);
    if (fd < 0) return;

    u32 cluster_size = hdr->BPB_BytsPerSec * hdr->BPB_SecPerClus;
    off_t data_area_start_offset = (off_t)(hdr->BPB_RsvdSecCnt + hdr->BPB_NumFATs * hdr->BPB_FATSz32) * hdr->BPB_BytsPerSec;
    u32 current_cluster = start_cluster;
    u32 bytes_remaining = file_size;

    // 循环读取文件簇链，直到文件写完或遇到坏簇
    while (bytes_remaining > 0 && current_cluster < 0x0FFFFFF7) {
        off_t cluster_offset = data_area_start_offset + (off_t)(current_cluster - hdr->BPB_RootClus) * cluster_size;
        u32 bytes_to_write = (bytes_remaining < cluster_size) ? bytes_remaining : cluster_size;
        write(fd, mmap_ptr + cluster_offset, bytes_to_write);
        bytes_remaining -= bytes_to_write;
        current_cluster = fat_table[current_cluster];
    }

    close(fd);

    memset(SHA,0,sizeof(SHA));
    strcpy(SHA, "sha1sum ");
    // 对位于输出目录中的文件执行 sha1sum
    strcat(SHA, full_path);
    system(SHA);
}

// 判断是否为短文件名
int judge(int x){
    for(int i=x;i<x+8;i++){
        if(mmap_ptr[i]=='~')
            return 0;
    }
    return 1;
}
// 从LFN片段中读取字符
int read_lfn_frag(char* dest, int* index_ptr, u8* src, int count) {
    for (int k = 0; k < count; ++k) {
        if (*index_ptr >= 79) 
            return 1; // 防止缓冲区溢出
        dest[*index_ptr] = *src;
        if (*src == 0x00) { // 找到结尾
            return 1;
        }
        (*index_ptr)++;
        src += 2;
    }
    return 0; // 未找到结尾
}

int findname(int x){
    int temp=x;
    if (judge(x)) {
    // 计算从 temp 开始，到第一个空格之前的字符数
    size_t name_len = strcspn((char *)(mmap_ptr + temp), " ");
    memcpy(filename, (char *)(mmap_ptr + temp), name_len);
    filename[name_len] = '\0'; 
    strcat(filename,".bmp");
    return 1;
    }
    else{
        int tempp=x-sizeof(struct fat32dent);
        int cnt=1;
        while(1){
            if((unsigned char)mmap_ptr[tempp]==(unsigned char)cnt){
                tempp-=sizeof(struct fat32dent);
                cnt++;
            }
            else if((unsigned char)mmap_ptr[tempp]==((unsigned char)cnt|(char)0x40)){   // 找到起始位置
                break;
            }
            else 
                return 0;    
        }
        // LFN格式校验
        for(int i=28;i<32;i++){
            if(mmap_ptr[tempp+i]!=(char)0xff)
                return 0;
        }
        memset(filename, 0, sizeof(filename));
        int i=0, j=0;
            for(j=x-sizeof(struct fat32dent); j>=tempp; j-=sizeof(struct fat32dent)){
            
                // 如果任何一个片段找到了结尾，就直接跳出主循环
                if (read_lfn_frag(filename, &i, (u8 *)(mmap_ptr + j + 0x1), 5)) break;
                if (read_lfn_frag(filename, &i, (u8 *)(mmap_ptr + j + 0xe), 6)) break;
                if (read_lfn_frag(filename, &i, (u8 *)(mmap_ptr + j + 0x1c), 2)) break;
            }
            return 1;
        }
}
 
int main(int argc, char *argv[]) {
    // 定义输出目录并确保它存在
    const char *output_dir = "tmp";
    struct stat st_dir = {0};
    if (stat(output_dir, &st_dir) == -1) {
        mkdir(output_dir, 0755);
    }

    int fd = open(argv[1], O_RDONLY);
    // 使用 fstat 获取实际文件大小
    struct stat st;
    fstat(fd, &st);
    off_t fs_size = st.st_size;
    mmap_ptr = (char *)mmap(NULL, fs_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);

    struct fat32hdr *hdr = (struct fat32hdr *)mmap_ptr;
    u32 cluster_size = hdr->BPB_BytsPerSec * hdr->BPB_SecPerClus;// 簇大小
    off_t data_area_start_offset = (off_t)(hdr->BPB_RsvdSecCnt + hdr->BPB_NumFATs * hdr->BPB_FATSz32) * hdr->BPB_BytsPerSec;// 数据区起始偏移量

    // 【新增】获取FAT表的起始位置指针
    u32 *fat_table = (u32 *)(mmap_ptr + hdr->BPB_RsvdSecCnt * hdr->BPB_BytsPerSec);

    // 核心扫描逻辑被保留，但我们扫描直到文件末尾
    for(off_t offset = data_area_start_offset; offset < fs_size - 11; offset++){
        // 检查一个潜在目录项的扩展名部分是否为 "BMP"
        if(mmap_ptr[offset + 8] == 'B' && mmap_ptr[offset + 9] == 'M' && mmap_ptr[offset + 10] == 'P'){
            
            // 将找到的位置转换为我们的 fat32dent 结构体指针
            struct fat32dent *dent = (struct fat32dent *)(mmap_ptr + offset);
      
            if((unsigned char)dent->DIR_Name[0] == 0xe5)
                continue;

            // 组合结构体中的高位和低位簇号
            u32 file_cluster = (dent->DIR_FstClusHI << 16) | dent->DIR_FstClusLO;
            u32 file_size = dent->DIR_FileSize;

            if(file_cluster < hdr->BPB_RootClus || file_size == 0)
                continue;

            if(!findname(offset))
                continue;
      
            // 调用 output 函数并传入FAT表指针
           output(file_cluster, file_size, output_dir, hdr, fat_table);
        }
    }
    
    munmap(mmap_ptr, fs_size);
    return 0;
}

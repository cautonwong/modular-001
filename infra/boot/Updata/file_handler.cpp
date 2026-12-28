#include "file_handler.h"
#include "rom_api.h"
#include <stddef.h>
#include <string.h>

#define FILE_HANDLER_POOL_SIZE 3u
#define FLASH_PAGE_MASK (~(FLASH_ADDRESS)(FLASH_PAGE_SIZE - 1))

static FILE_ID file_pool[FILE_HANDLER_POOL_SIZE];
static uint8_t file_pool_buffers[FILE_HANDLER_POOL_SIZE][FLASH_PAGE_SIZE];
static uint8_t file_pool_used[FILE_HANDLER_POOL_SIZE];

static FLASH_ADDRESS page_base_of(const FILE_ID *file, off_t offset)
{
    return (FLASH_ADDRESS)(file->file_address + (FLASH_ADDRESS)offset)
           & FLASH_PAGE_MASK;
}

static void file_pool_release(FILE_ID *file)
{
    unsigned int index;

    for (index = 0u; index < FILE_HANDLER_POOL_SIZE; index++)
    {
        if (file == &file_pool[index])
        {
            file_pool_used[index] = 0u;
            break;
        }
    }
    file->data_buff = NULL;
}

FILE_ID* file_open(EEPROM_ADDRESS fileinfo_address, uint8_t mode){
    FILE_INFORMATION file_info;
    FILE_ID *file = NULL;
    unsigned int index;

    if (Get_File_Information(fileinfo_address, (uint8_t *)&file_info,
                             (int)sizeof(FILE_INFORMATION)) == -1){
        return NULL;
    }
    if(file_info.file_status == FILE_OPEN){
        return NULL;
    }
    if((mode == 0u) || (mode > FILEREAD_WRITE)){
        return NULL;
    }
    for (index = 0u; index < FILE_HANDLER_POOL_SIZE; index++){
        if (file_pool_used[index] == 0u){
            file = &file_pool[index];
            file_pool_used[index] = 1u;
            file->data_buff = file_pool_buffers[index];
            break;
        }
    }
    if (file == NULL){
        return NULL;
    }
    file->file_address = file_info.file_address;
    file->fileinfo_address = fileinfo_address;
    file->len = file_info.len;
    file->offset = 0;
    file->mode = mode;
    file->buff_change = 0;
    file->page_base = page_base_of(file, 0);
    file->buff_pos = (off_t)(file->file_address - file->page_base);
    if(File_Data_Read(file->page_base, file->data_buff, FLASH_PAGE_SIZE)
       != FLASH_PAGE_SIZE){
        file_pool_release(file);
        return NULL;
    }
    file_info.file_status = FILE_OPEN;
    return file;
}

int file_flush(FILE_ID *file){
    if (file == NULL || file->data_buff == NULL){
        return -1;
    }
    if(file->buff_change){
        if(File_Data_Write(file->page_base, file->data_buff, FLASH_PAGE_SIZE)
           != FLASH_PAGE_SIZE)
            return -1;
        file->buff_change = 0;
    }
    return 0;
}

int file_lseek(FILE_ID *file, off_t offset){
    FLASH_ADDRESS target_page;

    if (file == NULL || file->data_buff == NULL || offset < 0){
        return -1;
    }
    if(file->offset == offset)
        return (int)(file->len - file->offset);
    target_page = page_base_of(file, offset);
    if(target_page == file->page_base){
        if(file->mode & FILEWRITE_ONLY){
            file->offset = offset;
            if(file->len < file->offset){
                file->len = file->offset;
            }
        }
        else if (offset > file->len){
            return -1;
        }
        if(file->len < file->offset){
            return -1;
        }
        file->offset = offset;
        file->buff_pos = (off_t)((file->file_address
                                  + (FLASH_ADDRESS)file->offset)
                                 - file->page_base);
        return (int)(file->len - file->offset);
    }
    if(file_flush(file) == -1)
        return -1;
    if(file->mode & FILEWRITE_ONLY){
        file->buff_change = 0;
        if(File_Data_Read(target_page, file->data_buff, FLASH_PAGE_SIZE)
           != FLASH_PAGE_SIZE){
            (void)File_Data_Read(file->page_base, file->data_buff,
                                 FLASH_PAGE_SIZE);
            return -1;
        }
        file->page_base = target_page;
        file->offset = offset;
        file->buff_pos = (off_t)((file->file_address
                                  + (FLASH_ADDRESS)file->offset)
                                 - file->page_base);
        if(file->offset > file->len)
            file->len = file->offset;
    }
    if(file->mode & FILEREAD_ONLY){
        if(offset > file->len){
            return -1;
        }
        if(offset < file->len){
            if(File_Data_Read(target_page, file->data_buff, FLASH_PAGE_SIZE)
               != FLASH_PAGE_SIZE){
                (void)File_Data_Read(file->page_base, file->data_buff,
                                     FLASH_PAGE_SIZE);
                return -1;
            }
            file->page_base = target_page;
        }
        file->offset = offset;
        file->buff_pos = (off_t)((file->file_address
                                  + (FLASH_ADDRESS)file->offset)
                                 - file->page_base);
    }
    return (int)(file->len - file->offset);
}

int file_read(FILE_ID *file, uint8_t *data, off_t len){
    off_t real_len = 0;
    off_t buff_len;

    if (file == NULL || file->data_buff == NULL || data == NULL || len < 0)
        return -1;
    if((!(file->mode & FILEREAD_ONLY)) || file->offset >= file->len)
        return -1;
    len = (len > (file->len - file->offset)) ? (file->len - file->offset) : len;
    while(len > 0){
        buff_len = (len > (FLASH_PAGE_SIZE - file->buff_pos)) ?
                    (FLASH_PAGE_SIZE - file->buff_pos) : len;
        memcpy(data + real_len, &file->data_buff[file->buff_pos],
               (size_t)buff_len);
        file->buff_pos += buff_len;
        file->offset += buff_len;
        real_len += buff_len;
        len -= buff_len;
        if(file->buff_pos >= FLASH_PAGE_SIZE){
            FLASH_ADDRESS next_page;
            if(file_flush(file) == -1)
                return -1;
            if((file->offset < file->len) || (file->mode & FILEWRITE_ONLY)){
                next_page = page_base_of(file, file->offset);
                if(File_Data_Read(next_page, file->data_buff, FLASH_PAGE_SIZE)
                   != FLASH_PAGE_SIZE){
                    file->buff_pos -= buff_len;
                    file->offset -= buff_len;
                    (void)File_Data_Read(file->page_base, file->data_buff,
                                         FLASH_PAGE_SIZE);
                    return -1;
                }
                file->page_base = next_page;
                file->buff_pos = 0;
            }
        }
    }
    return (int)real_len;
}

int file_write(FILE_ID *file, uint8_t *data, off_t len){
    off_t real_len = 0;
    off_t buff_len;

    if (file == NULL || file->data_buff == NULL || data == NULL || len < 0)
        return -1;
    if(!(file->mode & FILEWRITE_ONLY))
        return -1;
    while(len > 0){
        buff_len = (len > (FLASH_PAGE_SIZE - file->buff_pos)) ?
                    (FLASH_PAGE_SIZE - file->buff_pos) : len;
        memcpy(&file->data_buff[file->buff_pos], data + real_len,
               (size_t)buff_len);
        file->buff_pos += buff_len;
        file->offset += buff_len;
        real_len += buff_len;
        len -= buff_len;
        file->buff_change = 1;
        if(file->offset > file->len)
            file->len = file->offset;
        if(file->buff_pos >= FLASH_PAGE_SIZE){
            FLASH_ADDRESS next_page;
            if(file_flush(file) == -1)
                return -1;
            next_page = page_base_of(file, file->offset);
            if(File_Data_Read(next_page, file->data_buff, FLASH_PAGE_SIZE)
               != FLASH_PAGE_SIZE){
                file->buff_pos -= buff_len;
                file->offset -= buff_len;
                (void)File_Data_Read(file->page_base, file->data_buff,
                                     FLASH_PAGE_SIZE);
                return -1;
            }
            file->page_base = next_page;
            file->buff_pos = 0;
        }
    }
    return (int)real_len;
}

int file_close(FILE_ID *file){
    FILE_INFORMATION file_info;

    if (file == NULL || file->data_buff == NULL)
        return -1;
    if (file_flush(file) != 0)
        return -1;
    file_info.file_address = file->file_address;
    file_info.len = file->len;
    file_info.file_status = FILE_CLOSE;
    if(Save_File_Information(file->fileinfo_address, (uint8_t *)&file_info,
                             (int)sizeof(FILE_INFORMATION)) == -1){
        file_pool_release(file);
        return -1;
    }
    file_pool_release(file);
    return 0;
}

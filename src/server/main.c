/*
 * Copyright (C) 2021 Amlogic Corporation.
 * Copyright (C) 2025 Phillip Choi for Hardkernel.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/*
 * This file has been modified by Phillip Choi (phillip.choi@hardkernel.com).
 * Original copyright belongs to Amlogic Corporation under Apache License 2.0.
 */

#include "player/player.h"

#define PROGRAM_NAME "odroid-player"

static void print_usage(void)
{
    fprintf(stderr, "Usage: %s [OPTIONS] PATH1 [PATH2] ...\n\n", PROGRAM_NAME);
    fprintf(stderr, "\t--file=FILE\t\tset playlist using a text file\n");
    fprintf(stderr, "\t--help\t\t\tprint this help\n");
    fprintf(stderr, "\t--loop=FALSE\t\tdisable loop (default is true)\n");
    fprintf(stderr, "\t--log-level=LEVEL\tset log level. 0: FATAL, 1: ERROR, "
                    "2:WARN, 3: INFO, 4: DEBUG (default: 1)\n\n");
}

static int  safe_sscanf(const char* data, const char* format, char* buffer,
                        size_t buf_len)
{
    char    safe_format[BUFFER_SIZE];

    if (buf_len == 0)
    {
        return 0;
    }

    snprintf(safe_format, sizeof(safe_format), format, (int)(buf_len - 1));

    return sscanf(data, safe_format, buffer);
}

static char*    purify_filename(char* filename)
{
    char*   start;
    char*   end;

    if (filename == NULL)
    {
        return NULL;
    }

    start = filename;
    while (isspace((unsigned char)*start))
    {
        start++;
    }

    if (*start == '\0')
    {
        *filename = '\0';
        return NULL;
    }

    end = start + strlen(start) - 1;
    while (end > start && isspace((unsigned char)*end))
    {
        end--;
    }

    end[1] = '\0';

    if (start != filename)
    {
        memmove(filename, start, strlen(start) + 1);
    }

    return filename;
}

static void free_filelist(char** filelist)
{
    size_t  idx;

    assert(filelist != NULL);

    idx = 0;
    while (filelist[idx] != NULL)
    {
        if (filelist[idx] != NULL)
        {
            free(filelist[idx]);
            filelist[idx] = 0;
            idx++;
        }
    }
}

static void fill_filelist(char* file, char** filelist)
{
    static size_t   file_idx;
    char            buffer[BUFFER_SIZE];

    assert(filelist != NULL);

    if (file == NULL || file[0] == '\0')
    {
        return;
    }

    if (file_idx > MAX_FILENUM)
    {
        LOG_ERROR("Too many files to play: %ld/%d", file_idx, MAX_FILENUM);
        return;
    }

    if (access(file, F_OK) != 0)
    {
        LOG_ERROR("couldn't access %s: %s", file, strerror(errno));
        return;
    }

    if (strlen(file) + 7 >= BUFFER_SIZE)
    {
        LOG_ERROR("file path is too long");
        return;
    }

    snprintf(buffer, sizeof(buffer), "file://%s", file);

    filelist[file_idx++] = strdup(buffer);
}

static bool check_option(char* arg, char* file_name, bool* file_flag,
                         bool* is_loop, int* level)
{
    FILE*   file;
    char    loop_buf[CHAR_BIT];
    char    log_buf[CHAR_BIT];
    int     log_level;

    if (strncmp(arg, "--help", 7) == 0)
    {
        print_usage();
        return true;
    }
    else if (safe_sscanf(arg, "--loop=%%%ds", loop_buf, sizeof(loop_buf)) > 0)
    {
        for (int i = 0; i < strlen(loop_buf); i++)
        {
            loop_buf[i] = tolower(loop_buf[i]);
        }

        if (strncmp(loop_buf, "false", 6) == 0 || strncmp(loop_buf, "0", 2) == 0)
        {
            *is_loop = false;
        }
    }
    else if (safe_sscanf(arg, "--log-level=%%%ds", log_buf, sizeof(log_buf)) > 0)
    {
        for (int i = 0; i < 8 && log_buf[i] != '\0'; i++)
        {
            if (isdigit(log_buf[i]) == 0)
            {
                LOG_ERROR("invalid log index: %s", log_buf);
                return false;
            }
        }

        log_level = atoi(log_buf);

        if (log_level < 0 || log_level > 4)
        {
            LOG_ERROR("invalid log level: %d", log_level);
            return false;
        }

        *level = log_level;
    }
    else if (safe_sscanf(arg, "--file=%%%ds", file_name, BUFFER_SIZE) > 0)
    {
        if (*file_flag == true)
        {
            LOG_ERROR("only one file should be provided");
            return false;
        }

        *file_flag = true;
    }
    else
    {
        LOG_ERROR("Invalid option");
        return false;
    }

    return true;
}

static bool handle_argument(int argc, char* argv[], bool* is_loop, int* level, 
                            char** filelist)
{
    FILE*   file;
    char*   file_ptr;
    bool    file_flag;
    bool    file_path_flag;
    char    file_name[BUFFER_SIZE];
    char    file_buf[BUFFER_SIZE];
    bool    ret;

    file_flag = false;
    file_path_flag = false;

    for (int i = 1; i < argc; i++)
    {
        if (strncmp(argv[i], "--", 2) == 0)
        {
            ret = check_option(argv[i], file_name, &file_flag, is_loop, level);
            if (ret == false)
            {
                return false;
            }

            if (file_flag == true)
            {
                if (file_path_flag == true)
                {
                    LOG_ERROR("specify file and path both is not allowed");
                    return false;
                }

                file = fopen(file_name, "rt");
                if (file == NULL)
                {
                    LOG_ERROR("couldn't open file: %s: %s", file_name,
                              strerror(errno));
                    return false;
                }

                while (fgets(file_buf, BUFFER_SIZE, file) != NULL)
                {
                    purify_filename(file_buf);
                    fill_filelist(file_buf, filelist);
                }

                fclose(file);
            }
        }
        else
        {
            if (file_flag == true)
            {
                LOG_ERROR("specify file and path both is not allowed");
                return false;
            }

            purify_filename(argv[i]);
            fill_filelist(argv[i], filelist);

            if (file_path_flag == false)
            {
                file_path_flag = true;
            }
        }
    }

    return true;
}

int main(int argc, char **argv)
{
    t_player*       player;
    char*           filelist[MAX_FILENUM];
    bool            is_loop;
    int             log_level, ret;

    if (argc < 2)
    {
        fprintf(stderr, "You must provide at least one file to play.\n\n");
        fprintf(stderr, "Usage: %s [OPTIONS] PATH1 [PATH2] ...", PROGRAM_NAME);
        fprintf(stderr, "\n\n");
        return EXIT_FAILURE;
    }

    is_loop = true;
    log_level = ERROR;
    memset(filelist, 0, sizeof(filelist));

    ret = handle_argument(argc, argv, &is_loop, &log_level, filelist);
    if (ret == false)
    {
        LOG_ERROR("couldn't parse command line argument");
        free_filelist(filelist);
        return EXIT_FAILURE;
    }

    if (access(SERVER_SOCKET_PATH, F_OK) == 0)
    {
        LOG_ERROR("socket(%s) is not removed.\n", SERVER_SOCKET_PATH);
        free_filelist(filelist);
        return EXIT_FAILURE;
    }

    player = create_player(is_loop, log_level);
    if (player == NULL)
    {
        LOG_ERROR("couldn't create player");
        free_filelist(filelist);
        return EXIT_FAILURE;
    }

    ret = prepare_player(player, filelist);
    if (ret == false)
    {
        LOG_ERROR("couldn't prepare player");
        free_filelist(filelist);
        goto close_player;
    }

    free_filelist(filelist);

    LOG_INFO("player start");

    ret = start_player(player);
    if (ret == false)
    {
        LOG_ERROR("couldn't start player");
        goto close_player;
    }

    wait_player(player);

close_player:
    clear_player(player);

    LOG_INFO("player quit");

    return EXIT_SUCCESS;
}


// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __BOARD_H__
# define __BOARD_H__

# include <dlfcn.h>
# include <errno.h>
# include <stdbool.h>
# include <stdlib.h>
# include <string.h>
# include <unistd.h>

# include "../utils/logger.h"

# define BOARD_LIB_PATH "/usr/lib/aarch64-linux-gnu/odroid-player/"

typedef struct s_board_handler
{
    void*   board_handle;
    void*   board;
    void*   (*board_init)(void);
    char*   (*board_get_board_name)(void*);
    char*   (*board_get_video_sink)(void*);
    char*   (*board_get_audio_sink)(void*);
    char**  (*board_get_env_list)(void*);
} t_board_handler;

int                 load_board(t_board_handler* handler);
int                 set_board(t_board_handler* handler);
t_board_handler*    create_board(void);
void                clear_board(t_board_handler* handler);

#endif /* __BOARD_H__ */


// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __BOARD_STRUCT_H__
# define __BOARD_STRUCT_H__

typedef struct s_board
{
    char*   name;
    char*   video_sink;
    char*   audio_sink;
    char**  env_list;
} t_board;

#endif /* __BOARD_STRUCE_H__ */


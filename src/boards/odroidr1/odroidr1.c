// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "odroidr1.h"

t_board*    board_init(void)
{
    t_board*    board;

    board = (t_board*)malloc(sizeof(t_board));
    if (board == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        return NULL;
    }

    board->name = "odroidr1";
    board->video_sink = "waylandsink fullscreen=true";
    board->audio_sink = "autoaudiosink";
    board->env_list = NULL;

    return board;
}


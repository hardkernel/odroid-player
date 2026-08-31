// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "odroidc5.h"

t_board*    board_init(void)
{
    t_board*    board;

    board = (t_board*)malloc(sizeof(t_board));
    if (board == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        return NULL;
    }

    board->name = "odroidc5";
    board->video_sink = "amlvideosink";
    board->audio_sink = "pulsesink";
    board->env_list = (char**)malloc(sizeof(char*) * 2 * 2 + 1);
    if (board->env_list == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        free(board);
        return NULL;
    }

    // Key-Value pair go to even and odd indices.
    // The list must be NULL-terminated.
    board->env_list[0] = strdup("GST_DEFAULT_V4L2_BUF_MODE");   // Key
    board->env_list[1] = strdup("DMA_BUF_IMPORT");              // Value
    board->env_list[2] = strdup("V4L2_SET_AMLOGIC_DW_MODE");
    board->env_list[3] = strdup("1");
    board->env_list[4] = NULL;                                  // End of list

    return board;
}


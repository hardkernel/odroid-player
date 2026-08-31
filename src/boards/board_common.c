// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include <assert.h>
#include <string.h>
#include "board_common.h"

char*   board_get_board_name(t_board* board)
{
    assert(board != NULL);

    return strdup(board->name);
}

char*   board_get_video_sink(t_board* board)
{
    assert(board != NULL);

    return strdup(board->video_sink);
}

char*   board_get_audio_sink(t_board* board)
{
    assert(board != NULL);

    return strdup(board->audio_sink);
}

char**  board_get_env_list(t_board* board)
{
    assert(board != NULL);

    return board->env_list;
}


// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include "command.h"

static char*    cmd_none(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__INVALID;

    return NULL;
}

static char*    cmd_play(Status* status, t_player* player)
{
    bool    paused;
    bool    no_pipeline;

    assert(player != NULL);

    *status = STATUS__SUCCESS;

    pthread_mutex_lock(&player->play_mutex);
    paused = player->paused;
    no_pipeline = (player->pipeline == 0);
    pthread_mutex_unlock(&player->play_mutex);

    if (paused)
    {
        /* PAUSED -> PLAYING */
        command_player(player, PLAY_CMD_RESUME);
    }
    else if (no_pipeline)
    {
        command_player(player, PLAY_CMD_REPLAY);
    }
    return strdup("play");
}

static char*    cmd_stop(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__SUCCESS;

    /* terminate running pipeline */
    command_player(player, PLAY_CMD_STOP);

    return strdup("stop");
}

static char*    cmd_pause(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__SUCCESS;

    /* PLAYING -> PAUSED */
    command_player(player, PLAY_CMD_PAUSE);

    return strdup("pause");
}

static char*    cmd_next(Status* status, t_player* player)
{
    char*   filename;
    int     filenum;
    int     idx;

    assert(player != NULL);

    *status = STATUS__SUCCESS;

    idx = get_playlist_cur_idx(player->playlist);
    filenum = get_playlist_filenum(player->playlist);
    if (idx + 1 >= filenum)
    {
        if (!player->loop)
        {
            return strdup("End of the playlist");
        }

        filename = strdup(get_playlist_uri(player->playlist, 0));
    }
    else
    {
        filename = strdup(get_playlist_uri(player->playlist, idx + 1));
    }

    command_player(player, PLAY_CMD_NEXT);

    return filename;
}

static char*    cmd_prev(Status* status, t_player* player)
{
    char*   filename;
    int     idx;

    assert(player != NULL);

    *status = STATUS__SUCCESS;

    idx = get_playlist_cur_idx(player->playlist);
    if (idx - 1 < 0)
    {
        return strdup("Start of the playlist");
    }

    filename = strdup(get_playlist_uri(player->playlist, idx - 1));

    command_player(player, PLAY_CMD_PREV);

    return filename;
}

/* not implemented */
static char*    cmd_quit(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__INVALID;

    return NULL;
}

/* not implemented */
static char*    cmd_seek(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__INVALID;

    return NULL;
}

/* this command should be delivered with
 * the STREAM type, not the COMMAND type.*/
static char*    cmd_time(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__INVALID;

    return NULL;
}

/* returns current uri file name */
static char*    cmd_uri(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__SUCCESS;

    return strdup(get_playlist_current_uri(player->playlist));
}

/* returns previous executed command */
static char*    cmd_ack(Status* status, t_player* player)
{
    assert(player != NULL);

    *status = STATUS__INVALID;

    if (player->prev_resp == NULL)
    {
        return strdup("couldn't find previous response");
    }

    return strdup(player->prev_resp->data[0]);
}

void init_cmd_array(OP_CMD* cmd_array)
{
    memset(cmd_array, 0, sizeof(OP_CMD) * CMD__CMD_COUNT);

    cmd_array[CMD__NONE] = cmd_none;
    cmd_array[CMD__PLAY] = cmd_play;
    cmd_array[CMD__STOP] = cmd_stop;
    cmd_array[CMD__PAUSE] = cmd_pause;
    cmd_array[CMD__NEXT] = cmd_next;
    cmd_array[CMD__PREV] = cmd_prev;
    cmd_array[CMD__QUIT] = cmd_quit;    /* not implemented */
    cmd_array[CMD__SEEK] = cmd_seek;    /* not implemented */
    cmd_array[CMD__TIME] = cmd_time;    /* stream command */
    cmd_array[CMD__URI] = cmd_uri;
    cmd_array[CMD__ACK] = cmd_ack;
}


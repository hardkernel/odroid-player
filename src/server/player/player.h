// SPDX-FileCopyrightText: 2025 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __PLAYER_H__
# define __PLAYER_H__

# include "board.h"
# include "playlist.h"
# include "pipeline.h"
# include "../client/client.h"
# include "../common.h"
# include "../response/response.h"
# include "../server/server.h"
# include "../stream/stream.h"
# include "../utils/queue.h"
# include "../utils/logger.h"
# include "../utils/watchdog.h"

typedef struct s_client_pool    t_client_pool;
typedef struct s_playlist       t_playlist;
typedef struct s_queue          t_queue;

typedef enum e_player_cmd
{
    PLAY_CMD_NONE = 0,
    PLAY_CMD_NEXT,
    PLAY_CMD_PREV,
    PLAY_CMD_STOP,
    PLAY_CMD_PAUSE,
    PLAY_CMD_RESUME,
    PLAY_CMD_REPLAY
} t_player_cmd;

typedef struct s_player
{
    t_playlist*         playlist;
    t_client_pool*      client_pool;
    t_queue*            queue;
    t_board_handler*    board_handler;
    t_pipeline*         pipeline;
    pthread_t           serv_thread_id;
    pthread_t           resp_thread_id;
    pthread_t           strm_thread_id;
    pthread_t           wtdg_thread_id;
    pthread_t           play_thread_id;
    pthread_mutex_t     player_mutex;
    pthread_mutex_t     play_mutex;
    pthread_cond_t      play_cond;
    bool                running;
    bool                loop;
    bool                paused;
    bool                stopped;
    fd_set              serv_set;
    fd_set              strm_set;
    int                 serv_maxfd;
    int                 strm_maxfd;
    t_node*             prev_resp;
    t_player_cmd        pending_command;
    int                 log_level;
} t_player;

t_player*   create_player(bool is_loop, int log_level);
bool        prepare_player(t_player* player, char** filelist);
bool        start_player(t_player* player);
void        clear_player(t_player* player);
void        wait_player(t_player* player);
bool        command_player(t_player* player, t_player_cmd command);
bool        get_player_running(t_player* player);
void        set_player_running(t_player* player, bool flag);
long long   get_player_position(t_player* player);
long long   get_player_duration(t_player* player);

#endif /* __PLAYER_H__ */


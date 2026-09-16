// SPDX-FileCopyrightText: 2025 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include "player.h"

t_player*   g_player;

static void*    run_player(void* data);
static bool     forward_playlist(t_player* player);
static bool     backward_playlist(t_player* player);

static void interrupt_handler(int signum)
{
    if (signum == SIGINT)
    {
        LOG_INFO("interrupt hander called");
        unlink(SERVER_SOCKET_PATH);
        start_watchdog_timer(g_player);
        set_player_running(g_player, false);
        stop_watchdog_timer(g_player);
    }
}

t_player*   create_player(bool is_loop, int log_level)
{
    t_player*           player;
    t_playlist*         playlist;
    t_client_pool*      client_pool;
    t_queue*            queue;
    t_board_handler*    board_handler;

    set_log_level(log_level);

    player = (t_player*)malloc(sizeof(t_player));
    if (player == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        return NULL;
    }

    playlist = create_playlist();
    if (playlist == NULL)
    {
        LOG_ERROR("couldn't create new playelist");
        free(player);
        return NULL;
    }

    client_pool = create_client_pool();
    if (client_pool == NULL)
    {
        LOG_ERROR("couldn't create new client pool");
        free(player);
        clear_playlist(playlist);
        return NULL;
    }

    queue = create_queue();
    if (queue == NULL)
    {
        LOG_ERROR("couldn't create new queue");
        free(player);
        clear_playlist(playlist);
        clear_client_pool(client_pool);
        return NULL;
    }

    board_handler = create_board();
    if (board_handler == NULL)
    {
        LOG_ERROR("couldn't create board handler");
        free(player);
        clear_playlist(playlist);
        clear_client_pool(client_pool);
        clear_queue(queue);
        return NULL;
    }

    player->playlist = playlist;
    player->client_pool = client_pool;
    player->queue = queue;
    player->board_handler = board_handler;
    player->pipeline = NULL; // TODO
    player->serv_thread_id = 0;
    player->resp_thread_id = 0;
    player->strm_thread_id = 0;
    player->wtdg_thread_id = 0;
    player->play_thread_id = 0;
    player->running = false;
    player->loop = is_loop;
    player->paused = false;
    player->stopped = false;
    player->serv_maxfd = 0;
    player->strm_maxfd = 0;
    player->prev_resp = NULL;
    player->pending_command = PLAY_CMD_NONE;
    player->log_level = log_level;

    FD_ZERO(&player->serv_set);
    FD_ZERO(&player->strm_set);

    pthread_mutex_init(&player->player_mutex, NULL);
    pthread_mutex_init(&player->play_mutex, NULL);
    pthread_cond_init(&player->play_cond, NULL);

    /* For signal handler */
    g_player = player;

    return player;
}

bool    prepare_player(t_player* player, char** filelist)
{
    size_t  filenum;
    int     ret;

    assert(player != NULL);

    for (size_t i = 0; filelist[i] != NULL; i++)
    {
        filenum = get_playlist_filenum(player->playlist);
        if (filenum >= MAX_FILENUM)
        {
            LOG_ERROR("too many files in the playlist");
            return false;
        }

        append_playlist(player->playlist, filelist[i]);
    }

    filenum = get_playlist_filenum(player->playlist);
    if (filenum == 0)
    {
        LOG_ERROR("no files to play");
        return false;
    }

    ret = load_board(player->board_handler);
    if (ret == false)
    {
        LOG_ERROR("failed to load board plugin on player");
        return false;
    }

    ret = set_board(player->board_handler);
    if (ret == false)
    {
        LOG_ERROR("failed to set board plugin on player");
        return false;
    }

    ret = init_pipeline(player->board_handler);
    if (ret == false)
    {
        LOG_ERROR("failed to set GStreamer pipeline on player");
        return false;
    }

    return true;
}

bool    start_player(t_player* player)
{
    struct sigaction    sa;
    sigset_t            mask;
    int                 ret;

    assert(player != NULL);

    set_player_running(player, true);

    /* Parent signals */
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sa.sa_handler = interrupt_handler;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGUSR1, &sa, NULL);
    sigaction(SIGUSR2, &sa, NULL);
    sigaction(SIGPIPE, &sa, NULL);

    sigemptyset(&mask);
    sigaddset(&mask, SIGPIPE);
    sigaddset(&mask, SIGUSR1);
    sigaddset(&mask, SIGUSR2);
    pthread_sigmask(SIG_BLOCK, &mask, NULL);

    ret = pthread_create(&player->strm_thread_id, NULL, run_stream, player);
    if (ret != 0)
    {
        LOG_ERROR("couldn't create stream thread");
        return false;
    }

    ret = pthread_create(&player->serv_thread_id, NULL, run_server, player);
    if (ret != 0)
    {
        LOG_ERROR("couldn't create server thread");
        return false;
    }

    ret = pthread_create(&player->resp_thread_id, NULL, run_response, player);
    if (ret != 0)
    {
        LOG_ERROR("couldn't create response thread");
        return false;
    }

    ret = pthread_create(&player->wtdg_thread_id, NULL, run_watchdog, player);
    if (ret != 0)
    {
        LOG_ERROR("couldn't create watchdog thread");
        return false;
    }
    pthread_detach(player->wtdg_thread_id);

    ret = pthread_create(&player->play_thread_id, NULL, run_player, player);
    if (ret != 0)
    {
        LOG_ERROR("couldn't create play thread");
        return false;
    }

    return true;
}

void    clear_player(t_player* player)
{
    assert(player != NULL);

    set_player_running(player, false);

    /* Ensure threads are joined. */
    if (player->play_thread_id != 0 || player->strm_thread_id != 0 ||
        player->serv_thread_id != 0 || player->resp_thread_id != 0)
    {
        set_player_running(player, false);
        wait_player(player);
    }

    clear_playlist(player->playlist);
    clear_client_pool(player->client_pool);
    clear_queue(player->queue);
    clear_board(player->board_handler);

    if (player->prev_resp != NULL)
    {
        remove_node(player->prev_resp);
    }

    pthread_cond_destroy(&player->play_cond);
    pthread_mutex_destroy(&player->play_mutex);
    pthread_mutex_destroy(&player->player_mutex);

    free(player);
}

void    wait_player(t_player* player)
{
    assert(player != NULL);

    LOG_DEBUG("wait_player");

    if (player->strm_thread_id != 0)
    {
        pthread_join(player->strm_thread_id, NULL);
        pthread_mutex_lock(&player->player_mutex);
        player->strm_thread_id = 0;
        pthread_mutex_unlock(&player->player_mutex);
    }

    if (player->serv_thread_id != 0)
    {
        pthread_join(player->serv_thread_id, NULL);
        pthread_mutex_lock(&player->player_mutex);
        player->serv_thread_id = 0;
        pthread_mutex_unlock(&player->player_mutex);
    }

    if (player->resp_thread_id != 0)
    {
        pthread_join(player->resp_thread_id, NULL);
        pthread_mutex_lock(&player->player_mutex);
        player->resp_thread_id = 0;
        pthread_mutex_unlock(&player->player_mutex);
    }

    if (player->play_thread_id != 0)
    {
        pthread_join(player->play_thread_id, NULL);
        pthread_mutex_lock(&player->player_mutex);
        player->play_thread_id = 0;
        pthread_mutex_unlock(&player->player_mutex);
    }
}

bool    get_player_running(t_player* player)
{
    bool    running;

    assert(player != NULL);

    pthread_mutex_lock(&player->player_mutex);
    running = player->running;
    pthread_mutex_unlock(&player->player_mutex);

    return running;
}

void    set_player_running(t_player* player, bool flag)
{
    assert(player != NULL);

    /* If flag is false, player starts preparing to stop */
    pthread_mutex_lock(&player->player_mutex);
    player->running = flag;
    pthread_mutex_unlock(&player->player_mutex);

    /* Send signal to waiting queue to inform flag is changed */
    pthread_mutex_lock(&player->queue->queue_mutex);
    player->queue->running = flag;
    pthread_cond_signal(&player->queue->queue_cond);
    pthread_mutex_unlock(&player->queue->queue_mutex);

    /* wake pipeline */
    pthread_mutex_lock(&player->play_mutex);
    if (flag == false && player->pipeline != NULL)
    {
        quit_pipeline(player->pipeline);
    }
    pthread_cond_signal(&player->play_cond);
    pthread_mutex_unlock(&player->play_mutex);

    /* send signal to pselect for stopping threads
     *  - response thread: will stop by queue
     *  - player thread: will stop by pipeline
     */
    if (flag == false)
    {
        pthread_mutex_lock(&player->player_mutex);

        if (player->strm_thread_id != 0)
        {
            pthread_kill(player->strm_thread_id, SIGUSR1);
        }

        if (player->serv_thread_id != 0)
        {
            pthread_kill(player->serv_thread_id, SIGUSR1);
        }

        pthread_mutex_unlock(&player->player_mutex);
    }
}

/* Command interface between player and server. */
bool    command_player(t_player* player, t_player_cmd command)
{
    t_pipeline* pipeline;

    assert(player != NULL);

    pthread_mutex_lock(&player->play_mutex);

    player->pending_command = command;
    pthread_cond_signal(&player->play_cond);

    pipeline = player->pipeline;
    if (pipeline > 0)
    {
        switch (command)
        {
            case PLAY_CMD_NEXT:
            case PLAY_CMD_PREV:
            case PLAY_CMD_STOP:
            case PLAY_CMD_REPLAY:
                quit_pipeline(pipeline);
                break;

            case PLAY_CMD_PAUSE:
                if (!player->paused && pause_pipeline(pipeline))
                {
                    LOG_DEBUG("PAUSED");
                    player->paused = true;
                }
                break;

            case PLAY_CMD_RESUME:
                if (player->paused && play_pipeline(pipeline))
                {
                    LOG_DEBUG("RESUME");
                    player->paused = false;
                }
                break;

            default:
                break;
        }
    }

    pthread_mutex_unlock(&player->play_mutex);
    return true;
}

long long   get_player_position(t_player* player)
{
    long long   pos;

    assert(player != NULL);

    pthread_mutex_lock(&player->play_mutex);
    if (player->pipeline == NULL)
    {
        pthread_mutex_unlock(&player->play_mutex);
        return -1;
    }
    pos = get_pipeline_position(player->pipeline);
    pthread_mutex_unlock(&player->play_mutex);

    return pos;
}

long long   get_player_duration(t_player* player)
{
    long long   dur;

    assert(player != NULL);

    pthread_mutex_lock(&player->play_mutex);
    if (player->pipeline == NULL)
    {
        pthread_mutex_unlock(&player->play_mutex);
        return -1;
    }
    dur = get_pipeline_duration(player->pipeline);
    pthread_mutex_unlock(&player->play_mutex);

    return dur;
}

static bool forward_playlist(t_player* player)
{
    int    cur;
    size_t filenum;
    char*  uri;

    filenum = get_playlist_filenum(player->playlist);
    cur = get_playlist_cur_idx(player->playlist);
    if (++cur >= filenum)
    {
        if (!player->loop)
        {
            return false;
        }
        LOG_DEBUG("end of filelist, but loop enabled");
        cur = 0; /* loop */
    }

    set_playlist_cur_idx(player->playlist, cur);

    uri = get_playlist_uri(player->playlist, cur);
    if (uri != NULL)
    {
        send_broadcast_message(player->client_pool, uri,
                               -1, STATUS__BRDINFO, CMD__URI);
    }

    return true;
}

static bool backward_playlist(t_player* player)
{
    int    cur;
    char*  uri;

    cur = get_playlist_cur_idx(player->playlist);
    if (cur-- <= 0)
    {
        return false;
    }

    set_playlist_cur_idx(player->playlist, cur);

    uri = get_playlist_uri(player->playlist, cur);
    if (uri != NULL)
    {
        send_broadcast_message(player->client_pool, uri,
                               -1, STATUS__BRDINFO, CMD__URI);
    }
    return true;
}

/* Player thread for continuous media playback.
 * Playback is handled by pipeline.
 */
static void* run_player(void* data)
{
    t_player*           player;
    t_pipeline*         pipeline;
    t_pipeline_event    event;
    char*               uri;
    int                 cur, ret;
    t_player_cmd        pending;
    t_player_cmd        wakeup;

    player = (t_player*)data;

    LOG_INFO("player thread is running...");

    while (get_player_running(player) == true)
    {
        /* pipeline is not created yet. waiting for the command. */
        pthread_mutex_lock(&player->play_mutex);
        while (player->stopped
               && player->pending_command == PLAY_CMD_NONE
               && get_player_running(player))
        {
            pthread_cond_wait(&player->play_cond, &player->play_mutex);
        }

        if (!get_player_running(player))
        {
            pthread_mutex_unlock(&player->play_mutex);
            break;
        }

        /* Case: STOP -> NEXT | PREV | PLAY */
        if (player->stopped && player->pending_command != PLAY_CMD_NONE)
        {
            wakeup = player->pending_command;
            player->pending_command = PLAY_CMD_NONE;
            player->stopped = false;
            pthread_mutex_unlock(&player->play_mutex);

            if (wakeup == PLAY_CMD_NEXT)
            {
                forward_playlist(player);
            }
            else if (wakeup == PLAY_CMD_PREV)
            {
                backward_playlist(player);
            }
        }
        else
        {
            pthread_mutex_unlock(&player->play_mutex);
        }

        cur = get_playlist_cur_idx(player->playlist);
        uri = get_playlist_uri(player->playlist, cur);
        if (uri == NULL)
        {
            LOG_ERROR("playlist returned NULL uri at index %d", cur);
            break;
        }

        LOG_DEBUG("spawning pipeline for uri: %s", uri);

        /* Create new GStreamer pipeline for playback */
        pipeline = create_pipeline(player->board_handler, uri);
        if (pipeline == NULL)
        {
            LOG_ERROR("failed to create pipeline for uri: %s", uri);
            usleep(500 * 1000); /* 500 ms */
            continue;
        }

        pthread_mutex_lock(&player->play_mutex);
        player->pipeline = pipeline;
        player->paused = false;
        pthread_mutex_unlock(&player->play_mutex);

        /* Change pipeline state to PLAY */
        ret = play_pipeline(pipeline);
        if (ret == false)
        {
            quit_pipeline(pipeline);
        }

        /* Wait until pipeline detect EOS | ERROR | quit_pipeline */
        event = run_pipeline(pipeline);

        /* Cleanup current pipeline state
         * and store pending_comamnd for new pipeline */
        pthread_mutex_lock(&player->play_mutex);
        pending = player->pending_command;
        player->pending_command = PLAY_CMD_NONE;
        player->pipeline = NULL;
        player->paused = false;
        pthread_mutex_unlock(&player->play_mutex);

        clear_pipeline(pipeline);
        pipeline = NULL;

        LOG_DEBUG("pipeline finished");

        if (!get_player_running(player))
        {
            break;
        }

        /* Back to the loop start and blocked in cond_wait */
        if (pending == PLAY_CMD_STOP)
        {
            LOG_DEBUG("pending: STOP");
            pthread_mutex_lock(&player->play_mutex);
            player->stopped = true;
            pthread_mutex_unlock(&player->play_mutex);
            continue;
        }

        /* Set previous media on playlist. */
        if (pending == PLAY_CMD_PREV)
        {
            LOG_DEBUG("pending: PREV");
            backward_playlist(player);
            continue;
        }

        /* Set same media on playlist. */
        if (pending == PLAY_CMD_REPLAY)
        {
            LOG_DEBUG("pending: REPLAY");
            continue;
        }

        /* Default action (EOS | ERROR | PLAY_CMD_NEXT) 
         * Set next media on playlist.
         */
        if (!forward_playlist(player))
        {
            LOG_DEBUG("end of playlist, stopping");
            set_player_running(player, false);
            break;
        }
    }

    set_player_running(player, false);

    LOG_INFO("play loop thread finished");

    return NULL;
}


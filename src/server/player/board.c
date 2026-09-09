// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include <stdio.h>
#include <assert.h>
#include "board.h"

char const* board_whitelist[] = {
    "odroidc5",
    "odroidr1"
};

int load_board(t_board_handler* handler)
{
    int count = sizeof(board_whitelist) / sizeof(board_whitelist[0]);
    int i;

    assert(handler != NULL);

    for (i = 0; i < count; i++)
    {
        char    lib_path[256];

        snprintf(lib_path, sizeof(lib_path), "%slibopserver_%s.so",
                 BOARD_LIB_PATH, board_whitelist[i]);

        handler->board_handle = dlopen(lib_path, RTLD_LAZY);
        if (handler->board_handle == NULL)
        {
            LOG_DEBUG("Couldn't load %s\n", lib_path);
            continue;
        }

        LOG_DEBUG("Loaded %s\n", lib_path);
        break;
    }

    if (handler->board_handle == NULL)
    {
        LOG_ERROR("Failed to load any board plugin from whitelist");
        return EXIT_FAILURE;
    }

    handler->board_init = dlsym(handler->board_handle, "board_init");
    if (handler->board_init == NULL)
    {
        LOG_ERROR("board_init: %s\n", dlerror());
        goto error;
    }

    handler->board_get_board_name = dlsym(handler->board_handle,
                                          "board_get_board_name");
    if (handler->board_get_board_name == NULL)
    {
        LOG_ERROR("board_get_board_name: %s\n", dlerror());
        goto error;
    }

    handler->board_get_video_sink = dlsym(handler->board_handle,
                                          "board_get_video_sink");
    if (handler->board_get_video_sink == NULL)
    {
        LOG_ERROR("board_get_video_sink: %s\n", dlerror());
        goto error;
    }

    handler->board_get_audio_sink = dlsym(handler->board_handle,
                                          "board_get_audio_sink");
    if (handler->board_get_audio_sink == NULL)
    {
        LOG_ERROR("board_get_audio_sink: %s\n", dlerror());
        goto error;
    }

    handler->board_get_env_list = dlsym(handler->board_handle,
                                        "board_get_env_list");
    if (handler->board_get_env_list == NULL)
    {
        LOG_ERROR("board_get_env_list: %s\n", dlerror());
        goto error;
    }

    return EXIT_SUCCESS;

error:
    dlclose(handler->board_handle);
    handler->board_handle = NULL;
    return EXIT_FAILURE;
}

int set_board(t_board_handler* handler)
{
    char*   board_name;

    assert(handler != NULL);

    handler->board = handler->board_init();
    if (handler->board == NULL)
    {
        LOG_ERROR("Failed to init board");
        return EXIT_FAILURE;
    }

    board_name = handler->board_get_board_name(handler->board);
    if (board_name == NULL)
    {
        LOG_ERROR("Failed to get board name");
        return EXIT_FAILURE;
    }

    LOG_INFO("Player board name: %s", board_name);

    free(board_name);

    return EXIT_SUCCESS;
}

t_board_handler*    create_board(void)
{
    t_board_handler*    handler;

    handler = (t_board_handler*)malloc(sizeof(t_board_handler));
    if (handler == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        return NULL;
    }

    handler->board_handle = NULL;
    handler->board = NULL;
    handler->board_init = NULL;
    handler->board_get_board_name = NULL;
    handler->board_get_video_sink = NULL;
    handler->board_get_audio_sink = NULL;
    handler->board_get_env_list = NULL;

    return handler;
}

void    clear_board(t_board_handler* handler)
{
    char**  env_list;

    assert(handler != NULL);

    if (handler->board_handle == NULL)
    {
        // board plugin is not loaded
        // This means board is not properly set
        return;
    }

    env_list = handler->board_get_env_list(handler->board);

    if (env_list != NULL)
    {
        int idx = 0;

        while (env_list[idx] != NULL)
        {
            free(env_list[idx]);
            idx++;
        }

        free(env_list);
    }

    dlclose(handler->board_handle);

    free(handler->board);
    free(handler);

    return;
}


// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __PIPELINE_H__
# define __PIPELINE_H__

#include <gst/video/videooverlay.h>
# include <gst/gst.h>

# include "board.h"
# include "../utils/logger.h"

typedef enum e_pipeline_event
{
    PIPELINE_EVENT_NONE = 0,
    PIPELINE_EVENT_EOS,
    PIPELINE_EVENT_ERROR,
    PIPELINE_EVENT_QUIT
} t_pipeline_event;

typedef struct s_pipeline
{
    GstElement*         playbin;
    GstElement*         video_sink;
    GstElement*         audio_sink;
    GSource*            bus_source;
    GMainContext*       context;
    volatile gint       quit_requested;
    t_pipeline_event    event;
    char*               error_msg;
} t_pipeline;

bool                init_pipeline(t_board_handler* handler);
t_pipeline*         create_pipeline(t_board_handler* handler, const char* uri);
void                clear_pipeline(t_pipeline* pipeline);
bool                play_pipeline(t_pipeline* pipeline);
bool                pause_pipeline(t_pipeline* pipeline);
t_pipeline_event    run_pipeline(t_pipeline* pipeline);
void                quit_pipeline(t_pipeline* pipeline);
gint64              get_pipeline_position(t_pipeline* pipeline);
gint64              get_pipeline_duration(t_pipeline* pipeline);

#endif /* __PIPELINE_H__ */


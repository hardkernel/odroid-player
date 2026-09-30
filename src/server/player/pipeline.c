// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#include "pipeline.h"

static GstElement*  make_sink(const char* target, const char* type);
static gboolean     bus_callback(GstBus* bus, GstMessage* msg, gpointer data);
static void         setup_element_callback(GstElement* playbin,
                                           GstElement* element, gpointer data);

bool    init_pipeline(t_board_handler* handler)
{
    GError* err;
    char**  envs;
    char*   version;
    int     idx, ret;

    assert(handler != NULL);

    LOG_DEBUG("init_pipeline");

    envs = handler->board_get_env_list(handler->board);
    idx = 0;
    while (envs != NULL && envs[idx] != NULL && envs[idx + 1] != NULL)
    {
        LOG_DEBUG("ENVS %s=%s", envs[idx], envs[idx + 1]);
        setenv(envs[idx], envs[idx + 1], 1);
        idx += 2;
    }

    if (gst_is_initialized())
    {
        LOG_DEBUG("pipeline is already initialized");
        return true;
    }

    err = NULL;
    ret = gst_init_check(NULL, NULL, &err);
    if (ret == false)
    {
        if (err == NULL)
        {
            LOG_ERROR("gst_init_check failed");
        }
        else
        {
            LOG_ERROR("gst_init_check failed: %s", err->message);
            g_error_free(err);
        }

        return false;
    }

    version = gst_version_string();
    LOG_DEBUG("pipeline initialized: %s", version);
    g_free(version);

    return true;
}

t_pipeline* create_pipeline(t_board_handler* handler, const char* uri)
{
    t_pipeline* pipeline;
    GstBus*     bus;
    char*       sink;

    assert(handler != NULL);
    assert(uri != NULL);

    LOG_DEBUG("create_pipeline");

    pipeline = (t_pipeline*)malloc(sizeof(t_pipeline));
    if (pipeline == NULL)
    {
        LOG_FATAL("malloc error: %s", strerror(errno));
        return NULL;
    }

    pipeline->playbin = gst_element_factory_make("playbin", "playbin");
    if (pipeline->playbin == NULL)
    {
        LOG_ERROR("couldn't create playbin");
        goto error;
    }

    // TODO : g_object_set 으로 엘리먼트 프로퍼티 설정하게 수정
    sink = handler->board_get_video_sink(handler->board);
    pipeline->video_sink = make_sink(sink, "video");
    free(sink);
    if (pipeline->video_sink == NULL)
    {
        goto error;
    }

    sink = handler->board_get_audio_sink(handler->board);
    pipeline->audio_sink = make_sink(sink, "audio");
    free(sink);
    if (pipeline->audio_sink == NULL)
    {
        goto error;
    }

    g_object_set(G_OBJECT(pipeline->playbin),
                 "uri", uri,
                 "video-sink", pipeline->video_sink,
                 "audio-sink", pipeline->audio_sink,
                 NULL);

    // for future use...
    // g_signal_connect(pipeline->playbin, "element-setup", 
    //                  G_CALLBACK(setup_element_callback), NULL);

    pipeline->video_sink = NULL;
    pipeline->audio_sink = NULL;

    bus = gst_element_get_bus(pipeline->playbin);
    pipeline->bus_source = gst_bus_create_watch(bus);
    gst_object_unref(bus);
    if (pipeline->bus_source == NULL)
    {
        LOG_ERROR("couldn't create bus watch");
        goto error;
    }

    /* set bus callback manually for custom context */
    g_source_set_callback(pipeline->bus_source, (GSourceFunc)bus_callback,
                          pipeline, NULL);

    /* separate bus event from default main context */
    pipeline->context = g_main_context_new();
    g_source_attach(pipeline->bus_source, pipeline->context);

    pipeline->quit_requested = 0;
    pipeline->event = PIPELINE_EVENT_NONE;
    pipeline->error_msg = NULL;

    LOG_DEBUG("pipeline created for uri=%s", uri);

    return pipeline;

error:
    clear_pipeline(pipeline);
    return NULL;
}

void    clear_pipeline(t_pipeline* pipeline)
{
    LOG_DEBUG("cleaning pipeline...");

    if (pipeline == NULL)
    {
        return;
    }

    if (pipeline->bus_source != NULL)
    {
        g_source_destroy(pipeline->bus_source);
        g_source_unref(pipeline->bus_source);
        LOG_DEBUG("bus_source destroyed");
    }

    if (pipeline->playbin != NULL)
    {
        LOG_DEBUG("change playbin state to NULL");
        gst_element_set_state(pipeline->playbin, GST_STATE_NULL);
        gst_object_unref(pipeline->playbin);
    }

    if (pipeline->video_sink != NULL)
    {
        gst_object_unref(pipeline->video_sink);
        LOG_DEBUG("video_sink destroyed");
    }

    if (pipeline->audio_sink != NULL)
    {
        gst_object_unref(pipeline->audio_sink);
        LOG_DEBUG("audio_sink destroyed");
    }

    if (pipeline->context != NULL)
    {
        g_main_context_unref(pipeline->context);
        LOG_DEBUG("context destroyed");
    }

    if (pipeline->error_msg != NULL)
    {
        free(pipeline->error_msg);
        LOG_DEBUG("free error_msg");
    }

    free(pipeline);
    LOG_DEBUG("free pipeline");
}

bool    play_pipeline(t_pipeline* pipeline)
{
    GstStateChangeReturn    ret;

    assert(pipeline != NULL);

    LOG_INFO("change pipeline state to PLAYING");

    ret = gst_element_set_state(pipeline->playbin, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE)
    {
        LOG_ERROR("couldn't set pipeline to PLAYING");
        return false;
    }

    return true;
}

bool    pause_pipeline(t_pipeline* pipeline)
{
    GstStateChangeReturn    ret;

    assert(pipeline != NULL);

    LOG_INFO("change pipeline state to PAUSED");

    ret = gst_element_set_state(pipeline->playbin, GST_STATE_PAUSED);
    if (ret == GST_STATE_CHANGE_FAILURE)
    {
        LOG_ERROR("couldn't set pipeline to PAUSED");
        return false;
    }

    return true;
}

t_pipeline_event    run_pipeline(t_pipeline* pipeline)
{
    assert(pipeline != NULL);

    LOG_DEBUG("run_pipeline");

    /* loop until quit_requested set 
     * use atomic operation rather than mutex because it is much simple */
    while (g_atomic_int_get(&pipeline->quit_requested) == 0)
    {
        /* wait until new event arrived */
        g_main_context_iteration(pipeline->context, TRUE);
    }

    if (pipeline->event == PIPELINE_EVENT_NONE)
    {
        pipeline->event = PIPELINE_EVENT_QUIT;
    }

    LOG_DEBUG("pipeline event return: %d", pipeline->event);

    return pipeline->event;
}

void    quit_pipeline(t_pipeline* pipeline)
{
    assert(pipeline != NULL);

    LOG_DEBUG("quit_pipeline");

    g_atomic_int_set(&pipeline->quit_requested, 1);
    g_main_context_wakeup(pipeline->context);
}

gint64  get_pipeline_position(t_pipeline* pipeline)
{
    gint64  pos;

    assert(pipeline != NULL);

    if (!gst_element_query_position(pipeline->playbin, GST_FORMAT_TIME, &pos))
    {
        return -1;
    }

    return pos;
}

gint64  get_pipeline_duration(t_pipeline* pipeline)
{
    gint64  dur;

    assert(pipeline != NULL);

    if (!gst_element_query_duration(pipeline->playbin, GST_FORMAT_TIME, &dur))
    {
        return -1;
    }

    return dur;
}

static GstElement*  make_sink(char const* target, char const* type)
{
    GstElement* sink;
    GError*     err;

    if (target == NULL || target[0] == '\0')
    {
        LOG_ERROR("empty %s sink", type);
        return NULL;
    }

    if (strchr(target, ' ') != NULL || strchr(target, '!') != NULL)
    {
        err = NULL;
        sink = gst_parse_bin_from_description(target, TRUE, &err);
        if (sink == NULL)
        {
            if (err != NULL)
            {
                LOG_ERROR("couldn't parse %s sink: %s, %s", type, target, 
                          err->message);
            }
            else
            {
                LOG_ERROR("couldn't parse %s sink '%s'", type, target);
            }

        }

        g_error_free(err);
    }
    else
    {
        sink = gst_element_factory_make(target, NULL);
        if (sink == NULL)
        {
            LOG_ERROR("couldn't create %s sink: %s", type, target);
        }

    }

    return sink;
}

static gboolean bus_callback(GstBus* bus, GstMessage* msg, gpointer data)
{
    t_pipeline* pipeline;

    (void)bus;

    pipeline = (t_pipeline*)data;

    switch (GST_MESSAGE_TYPE(msg))
    {
        case GST_MESSAGE_EOS:
        {
            LOG_DEBUG("bus message: EOS");
            pipeline->event = PIPELINE_EVENT_EOS;
            g_atomic_int_set(&pipeline->quit_requested, 1);
            break;
        }

        case GST_MESSAGE_ERROR:
        {
            GError* err;
            gchar*  dbg;

            err = NULL;
            dbg = NULL;

            LOG_DEBUG("bus message: ERROR");

            free(pipeline->error_msg);

            gst_message_parse_error(msg, &err, &dbg);
            if (err != NULL)
            {
                LOG_ERROR("pipeline error from %s: %s",
                          GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)), err);
                pipeline->error_msg = strdup(err->message);
            }
            else
            {
                LOG_ERROR("pipeline error from %s",
                          GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)));
                pipeline->error_msg = strdup("unknown");
            }

            if (dbg != NULL)
            {
                LOG_DEBUG("debug info: %s", dbg);
            }

            g_clear_error(&err);
            g_free(dbg);

            pipeline->event = PIPELINE_EVENT_ERROR;
            g_atomic_int_set(&pipeline->quit_requested, 1);
            break;
        }

        case GST_MESSAGE_WARNING:
        {
            GError* err;
            gchar*  dbg;

            err = NULL;
            dbg = NULL;

            LOG_DEBUG("bus message: WARNING");

            gst_message_parse_warning(msg, &err, &dbg);
            if (err != NULL)
            {
                LOG_WARN("pipeline warning from %s: %s",
                         GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)), err);
            }
            else
            {
                LOG_WARN("pipeline error from %s",
                         GST_OBJECT_NAME(GST_MESSAGE_SRC(msg)));
            }

            g_clear_error(&err);
            g_free(dbg);
            break;
        }

        case GST_MESSAGE_STATE_CHANGED:
        {
            GstState    old_state, new_state;

            /* only handle state change from main pipeline */
            if (GST_MESSAGE_SRC(msg) != GST_OBJECT(pipeline->playbin))
            {
                break;
            }

            gst_message_parse_state_changed(msg, &old_state, &new_state, NULL);

            LOG_DEBUG("pipeline state: %s -> %s",
                      gst_element_state_get_name(old_state),
                      gst_element_state_get_name(new_state));
            break;
        }

        case GST_MESSAGE_ASYNC_DONE:
        {
            LOG_DEBUG("bus message: ASYNC_DONE");
            break;
        }

        default:
            break;
    }

    return TRUE;
}

static void setup_element_callback(GstElement* playbin, GstElement* element,
                                   gpointer data)
{
    gchar*              name;
    gchar*              factory_name;
    GstElementFactory*  factory;

    name = gst_element_get_name(element);
    factory_name = NULL;
    factory = gst_element_get_factory(element);
    if (factory != NULL)
    {
        factory_name = gst_plugin_feature_get_name(GST_PLUGIN_FEATURE(factory));
    }

    LOG_DEBUG("setup_element_callback called");

    // TODO
    // g_strcmp0으로 찾고자 하는 엘리먼트 찾아서 g_object_set 하면 됨

    g_free(name);
}


#pragma once
enum obs_frontend_event {
 OBS_FRONTEND_EVENT_FINISHED_LOADING,OBS_FRONTEND_EVENT_PROFILE_CHANGED,
 OBS_FRONTEND_EVENT_STREAMING_STARTED,OBS_FRONTEND_EVENT_STREAMING_STOPPED,
 OBS_FRONTEND_EVENT_RECORDING_STARTED,OBS_FRONTEND_EVENT_RECORDING_STOPPED,
 OBS_FRONTEND_EVENT_OTHER
};
using callback=void(*)(obs_frontend_event,void*);
void obs_frontend_add_event_callback(callback,void*);
void obs_frontend_remove_event_callback(callback,void*);
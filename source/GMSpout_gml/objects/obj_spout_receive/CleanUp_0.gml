if (receiver > 0) spout_receiver_destroy(receiver);
if (own > 0) spout_sender_destroy(own);
spout_set_on_sources(undefined);
if (surface_exists(picture)) surface_free(picture);
if (surface_exists(scene)) surface_free(scene);

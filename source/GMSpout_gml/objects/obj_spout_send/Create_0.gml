/// GMSpout demo: sends an animated scene
lines = [];
t = 0;
scene = -1;
see_through = false;
alpha_mode = SpoutAlpha.Keep;
limit = 0;
half = false;
sender = spout_sender_create("GMSpout demo", function(_e) { vs_log_push(lines, vs_sender_event_text(_e)); });
if (sender < 0) vs_log_push(lines, "spout_sender_create: " + vs_error_name(sender) + " " + spout_last_error());

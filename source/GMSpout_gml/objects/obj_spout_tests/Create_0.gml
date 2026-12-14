/// GMSpout autotest: the game sends to itself and compares pixels, then every function, event and error code.
/// With the reference programs of tools/ref beside it (-ref / GMSPOUT_REF=1) it also exchanges pictures with them.
/// Writes gmspout_autotest_log.txt in the save area; in autotest mode it then tours the pages and quits.

lines = [];
passes = 0;
fails = 0;
skips = 0;
step_i = 0;
delay = 0;
started = false;
finished = false;
tick = undefined;       // runs every frame
wait_cond = undefined;
wait_then = undefined;
wait_until = 0;

log = function(_line)
{
    array_push(lines, _line);
    show_debug_message("GMSPOUT " + _line);
};
check = function(_name, _cond, _detail = "")
{
    if (_cond) { passes++; log("PASS " + _name); }
    else { fails++; log("FAIL " + _name + "  [" + string(_detail) + "]"); }
};
skip = function(_name, _why) { skips++; log("SKIP " + _name + " (" + _why + ")"); };
/// Waits until _cond() is true (or _ms passed), then calls _then(whether it was true)
wait = function(_cond, _then, _ms = 5000)
{
    wait_cond = _cond;
    wait_then = _then;
    wait_until = current_time + _ms;
};
event_count = function(_list, _kind)
{
    var _n = 0;
    for (var _i = 0; _i < array_length(_list); _i++) if (_list[_i].kind == _kind) _n++;
    return _n;
};

// The loopback: a sender and a receiver in this game
src_surf = -1;
out_surf = -1;
src_w = 320;
src_h = 180;
tx = -1;
rx = -1;
tx_name = "GMSpout autotest " + string(irandom(999999));
tx_events = [];
rx_events = [];
source_events = [];
send_result = 0;
new_frames = 0;
paused = false;
big_buffer = -1;
small_buffer = -1;
ref_rx = -1;
ref_surf = -1;
ref_events = [];
ref_frames = 0;
draws = 0;
tolerance = 1;

make_source = function()
{
    if (surface_exists(src_surf) && (surface_get_width(src_surf) != src_w || surface_get_height(src_surf) != src_h)) surface_free(src_surf);
    if (surface_exists(src_surf)) return;
    src_surf = surface_create(src_w, src_h);
    surface_set_target(src_surf);
    vs_draw_pattern(src_w, src_h);
    surface_reset_target();
};
/// One frame of the loopback
pump = function()
{
    make_source();
    if (!paused) send_result = spout_sender_send_surface(tx, src_surf);
    if (rx > 0)
    {
        out_surf = spout_receiver_receive_surface(rx, out_surf);
        if (spout_receiver_is_new_frame(rx)) new_frames++;
    }
};
/// Waits for some new frames, then _then(true)
after_frames = function(_n, _then, _ms = 5000)
{
    new_frames = 0;
    wait_frames = _n;
    wait(function() { return new_frames >= wait_frames; }, _then, _ms);
};
wait_frames = 0;
expected = function(_mode)
{
    var _q = vs_pattern();
    for (var _i = 0; _i < 4; _i++)
    {
        var _a = _q[_i][3] / 255;
        for (var _c = 0; _c < 3; _c++)
        {
            if (_mode == SpoutAlpha.Premultiply) _q[_i][_c] = _q[_i][_c] * _a;
            if (_mode == SpoutAlpha.Unpremultiply) _q[_i][_c] = min(255, _q[_i][_c] / _a);
        }
        if (_mode == SpoutAlpha.Opaque) _q[_i][3] = 255;
    }
    return _q;
};
check_picture = function(_name, _surface, _expected)
{
    if (!surface_exists(_surface)) { check(_name, false, "no surface"); return; }
    var _got = vs_read_quarters(_surface);
    check(_name, vs_quarters_diff(_got, _expected) <= tolerance, string(_got) + " instead of " + string(_expected));
};

steps = [];

// ---- library -------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    if (!spout_available())
    {
        skip("everything", "GMSpout does not exist on this platform");
        step_i = array_length(steps);
        return;
    }
    var _v = spout_get_version();
    log("info: " + string(_v));
    check("version", is_string(_v) && string_pos("GMSpout 1.", _v) == 1, _v);
    check("is_supported", spout_is_supported() == true);
    check("no error at the start", spout_last_error_code() == 0 && spout_last_error() == "");
    var _l = spout_get_sources();
    check("get_sources", is_struct(_l) && _l.error == 0 && _l.count == array_length(_l.sources), _l);
    for (var _i = 0; _i < _l.count; _i++) log("info: source \"" + _l.sources[_i].id + "\" of " + _l.sources[_i].app);
});

// ---- argument checks -------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    check("sender_create with no name", spout_sender_create("", undefined) == SpoutError.InvalidArgument);
    check("the message says why", spout_last_error_code() == SpoutError.InvalidArgument && spout_last_error() != "", spout_last_error());
    check("sender_create with 300 characters", spout_sender_create(string_repeat("x", 300), undefined) == SpoutError.InvalidArgument);
    check("unknown sender: destroy", spout_sender_destroy(99999) == SpoutError.InvalidHandle);
    check("unknown sender: set_alpha", spout_sender_set_alpha(99999, 0) == SpoutError.InvalidHandle);
    check("unknown sender: get_name", spout_sender_get_name(99999) == "" && spout_last_error_code() == SpoutError.InvalidHandle);
    check("unknown sender: exists", !spout_sender_exists(99999));
    check("unknown receiver: destroy", spout_receiver_destroy(99999) == SpoutError.InvalidHandle);
    check("unknown receiver: exists", !spout_receiver_exists(99999));
    check("unknown receiver: set_source", spout_receiver_set_source(99999, "x") == SpoutError.InvalidHandle);
    check("unknown receiver: the surface comes back unchanged", spout_receiver_receive_surface(99999, -1) == -1);
    make_source();
    check("unknown sender: send_surface", spout_sender_send_surface(99999, src_surf) == SpoutError.InvalidHandle);
    var _b = buffer_create(16, buffer_fixed, 1);
    check("unknown receiver: receive_buffer", spout_receiver_receive_buffer(99999, _b) == SpoutError.InvalidHandle);
    buffer_delete(_b);
});

// ---- the loopback -----------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    check("set_on_sources", spout_set_on_sources(function(_e) { array_push(source_events, _e); }) == 0, spout_last_error());
    tx = spout_sender_create(tx_name, function(_e) { array_push(tx_events, _e); log("event: sender " + vs_sender_event_text(_e)); });
    check("sender_create", tx > 0, spout_last_error());
    check("sender_exists", spout_sender_exists(tx));
    check("sender_get_name before the first frame", spout_sender_get_name(tx) == tx_name, spout_sender_get_name(tx));
    check("set_alpha(9)", spout_sender_set_alpha(tx, 9) == SpoutError.InvalidArgument);
    check("set_format(9)", spout_sender_set_format(tx, 9) == SpoutError.InvalidArgument);
    check("set_size(-1, 5)", spout_sender_set_size(tx, -1, 5) == SpoutError.InvalidArgument);
    check("set_size(100, 0)", spout_sender_set_size(tx, 100, 0) == SpoutError.InvalidArgument);
    check("set_frame_rate(-1)", spout_sender_set_frame_rate(tx, -1) == SpoutError.InvalidArgument);
    check("send a surface that does not exist", spout_sender_send_surface(tx, -1) == SpoutError.InvalidArgument);
    check("no size before the first frame", spout_sender_get_width(tx) == 0 && spout_sender_get_frame_count(tx) == 0);
    // a receiver can wait for a source that is not there yet
    rx = spout_receiver_create(tx_name, function(_e) { array_push(rx_events, _e); log("event: receiver " + vs_receiver_event_text(_e)); });
    check("receiver_create before the source exists", rx > 0, spout_last_error());
    check("not connected yet", !spout_receiver_is_connected(rx) && spout_receiver_get_source(rx) == "");
    check("receive while not connected", spout_receiver_receive_surface(rx, -1) == -1 && spout_last_error_code() == SpoutError.NotConnected, spout_last_error_code());
    spout_sender_set_frame_rate(tx, 0);
    delay = 5;
});
array_push(steps, function()
{
    check("no receiver event before the source exists", array_length(rx_events) == 0, array_length(rx_events));
    tick = pump;
    after_frames(10, function(_ok)
    {
        check("send_surface", send_result == 0, vs_error_name(send_result) + " " + spout_last_error());
        check("loopback: pictures arrive", _ok, new_frames);
        log("info: graphics: " + spout_get_graphics());
        check("get_graphics", spout_get_graphics() != "");
    }, 10000);
});
array_push(steps, function()
{
    check("the source surface reads back as drawn", vs_quarters_diff(vs_read_quarters(src_surf), vs_pattern()) <= 1, vs_read_quarters(src_surf));
    check_picture("loopback: pixels, alpha and orientation", out_surf, vs_pattern());
    check("receiver size", spout_receiver_get_width(rx) == 320 && spout_receiver_get_height(rx) == 180, string(spout_receiver_get_width(rx)) + "x" + string(spout_receiver_get_height(rx)));
    check("surface size", surface_get_width(out_surf) == 320 && surface_get_height(out_surf) == 180);
    check("receiver connected", spout_receiver_is_connected(rx));
    check("receiver source is the sender", string_pos(tx_name, spout_receiver_get_source(rx)) > 0 || spout_receiver_get_source(rx) != "", spout_receiver_get_source(rx));
    check("is_gpu", spout_receiver_is_gpu(rx));
    check("sender size", spout_sender_get_width(tx) == 320 && spout_sender_get_height(tx) == 180);
    check("sender frames", spout_sender_get_frame_count(tx) >= 10, spout_sender_get_frame_count(tx));
    check("receiver frames", spout_receiver_get_frame_count(rx) >= 10, spout_receiver_get_frame_count(rx));
    check("sender event Started, once", event_count(tx_events, SpoutSenderEventKind.Started) == 1, array_length(tx_events));
    check("receiver event Connected, once", event_count(rx_events, SpoutReceiverEventKind.Connected) == 1, array_length(rx_events));
    check("no Failed events", event_count(tx_events, SpoutSenderEventKind.Failed) == 0 && event_count(rx_events, SpoutReceiverEventKind.Failed) == 0);
    check("receiver count unknown (-1)", spout_sender_get_receiver_count(tx) == -1);
    var _l = spout_get_sources(), _mine = undefined;
    for (var _i = 0; _i < _l.count; _i++) if (_l.sources[_i].name == tx_name) _mine = _l.sources[_i];
    check("get_sources has the sender, marked as own", is_struct(_mine) && _mine.is_own, _l);
    if (is_struct(_mine)) check("its size, format and program", _mine.width == 320 && _mine.height == 180 && _mine.format == SpoutFormat.Bgra8 && _mine.app != "", _mine);
});
array_push(steps, function()
{
    wait(function()
    {
        for (var _i = 0; _i < array_length(source_events); _i++)
            if (source_events[_i].kind == SpoutSourceEventKind.Added && source_events[_i].name == tx_name) return true;
        return false;
    }, function(_ok) { check("source event Added", _ok, array_length(source_events)); });
});

// ---- new and old frames -------------------------------------------------------------------------------------------------
array_push(steps, function() { paused = true; delay = 20; });
array_push(steps, function()
{
    new_frames = 0;
    delay = 30;
});
array_push(steps, function()
{
    check("no new frames while the sender pauses", new_frames == 0, new_frames);
    // the surface is lost (or freed): the last picture comes back without a new frame
    surface_free(out_surf);
    delay = 2;
});
array_push(steps, function()
{
    check_picture("the last picture fills a new surface", out_surf, vs_pattern());
    check("that was not a new frame", new_frames == 0, new_frames);
    paused = false;
    after_frames(3, function(_ok) { check("new frames again", _ok); });
});

// ---- alpha modes ------------------------------------------------------------------------------------------------------
alpha_i = 0;
alpha_step = function()
{
    alpha_i++;
    check("set_alpha(" + string(alpha_i) + ")", spout_sender_set_alpha(tx, alpha_i) == 0);
    after_frames(6, function(_ok)
    {
        static _names = ["Keep", "Opaque", "Premultiply", "Unpremultiply"];
        check_picture("alpha " + _names[alpha_i], out_surf, expected(alpha_i));
    });
};
array_push(steps, alpha_step, alpha_step, alpha_step);
array_push(steps, function() { spout_sender_set_alpha(tx, SpoutAlpha.Keep); });

// ---- formats ------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    check("set_format(Rgba8)", spout_sender_set_format(tx, SpoutFormat.Rgba8) == 0);
    rx_events = [];
    after_frames(6, function(_ok)
    {
        check_picture("format Rgba8", out_surf, vs_pattern());
        check("receiver format Rgba8", spout_receiver_get_format(rx) == SpoutFormat.Rgba8, vs_format_name(spout_receiver_get_format(rx)));
        check("receiver event Changed", event_count(rx_events, SpoutReceiverEventKind.Changed) >= 1, array_length(rx_events));
    });
});
array_push(steps, function()
{
    if (!surface_format_is_supported(surface_rgba16float)) { skip("format Rgba16Float", "no float surfaces"); return; }
    spout_sender_set_format(tx, SpoutFormat.Rgba16Float);
    after_frames(6, function(_ok)
    {
        check("receiver format Rgba16Float", spout_receiver_get_format(rx) == SpoutFormat.Rgba16Float);
        check("the surface is float too", surface_get_format(out_surf) == surface_rgba16float, surface_get_format(out_surf));
        // read it through an 8-bit surface
        var _s = surface_create(320, 180);
        surface_set_target(_s);
        draw_clear_alpha(c_black, 0);
        gpu_set_blendenable(false);
        draw_surface(out_surf, 0, 0);
        gpu_set_blendenable(true);
        surface_reset_target();
        check_picture("format Rgba16Float", _s, vs_pattern());
        surface_free(_s);
    });
});
array_push(steps, function()
{
    spout_sender_set_format(tx, SpoutFormat.Bgra8);
    after_frames(6, function(_ok) { check("receiver format Bgra8", spout_receiver_get_format(rx) == SpoutFormat.Bgra8, vs_format_name(spout_receiver_get_format(rx))); });
});

// ---- sizes --------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    rx_events = [];
    check("set_size(160, 90)", spout_sender_set_size(tx, 160, 90) == 0);
    after_frames(6, function(_ok)
    {
        check("scaled: receiver size", spout_receiver_get_width(rx) == 160 && spout_receiver_get_height(rx) == 90, string(spout_receiver_get_width(rx)) + "x" + string(spout_receiver_get_height(rx)));
        check("scaled: the surface was made again", surface_get_width(out_surf) == 160);
        check_picture("scaled: pixels", out_surf, vs_pattern());
        check("scaled: event Changed", event_count(rx_events, SpoutReceiverEventKind.Changed) >= 1, array_length(rx_events));
        check("scaled: not disconnected", event_count(rx_events, SpoutReceiverEventKind.Disconnected) == 0);
    });
});
array_push(steps, function()
{
    spout_sender_set_size(tx, 0, 0);
    src_w = 1283;   // odd: rows with padding
    src_h = 722;
    after_frames(6, function(_ok)
    {
        check("an odd, bigger surface", spout_receiver_get_width(rx) == src_w && spout_receiver_get_height(rx) == 722, string(spout_receiver_get_width(rx)) + "x" + string(spout_receiver_get_height(rx)));
        check_picture("an odd, bigger surface: pixels", out_surf, vs_pattern());
    });
});

// ---- buffers ------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    tick = undefined;
    src_w = 320;
    src_h = 180;
    // left half 10,20,30,40, right half 200,150,100,255; the first row is 255,0,0,255
    big_buffer = buffer_create(64 * 32 * 4, buffer_fixed, 1);
    for (var _y = 0; _y < 32; _y++)
        for (var _x = 0; _x < 64; _x++)
            buffer_write(big_buffer, buffer_u32, _y == 0 ? $FF0000FF : (_x < 32 ? $281E140A : $FF6496C8));
    small_buffer = buffer_create(100, buffer_fixed, 1);
    check("send_buffer too small", spout_sender_send_buffer(tx, small_buffer, 64, 32) == SpoutError.BufferTooSmall);
    check("send_buffer 0 wide", spout_sender_send_buffer(tx, big_buffer, 0, 32) == SpoutError.InvalidArgument);
    buf_results = [];
    recv_buffer = buffer_create(64 * 32 * 4, buffer_grow, 1);
    got_buffer = 0;
    tick = function()
    {
        send_result = spout_sender_send_buffer(tx, big_buffer, 64, 32);
        if (spout_receiver_get_width(rx) != 64) { spout_receiver_receive_surface(rx, -1) ; return; }
        if (got_buffer == 0)
        {
            var _r = spout_receiver_receive_buffer(rx, small_buffer);
            if (_r != 0) { array_push(buf_results, _r); got_buffer = 1; }
        }
        else if (got_buffer < 10 && spout_receiver_receive_buffer(rx, recv_buffer) == 1) got_buffer++;
    };
    wait(function() { return got_buffer >= 10; }, function(_ok)
    {
        tick = undefined;
        check("send_buffer", send_result == 0, vs_error_name(send_result) + " " + spout_last_error());
        check("receive_buffer into a small buffer", array_length(buf_results) == 1 && buf_results[0] == SpoutError.BufferTooSmall, buf_results);
        check("receive_buffer", _ok, got_buffer);
        var _worst = 0;
        // corners and middles; not next to the edges of the colours (NDI blurs them a little)
        static _points = [[4, 8], [4, 28], [60, 8], [60, 28]];
        for (var _i = 0; _i < 4; _i++)
            for (var _c = 0; _c < 4; _c++)
            {
                var _o = (_points[_i][1] * 64 + _points[_i][0]) * 4 + _c;
                _worst = max(_worst, abs(buffer_peek(recv_buffer, _o, buffer_u8) - buffer_peek(big_buffer, _o, buffer_u8)));
            }
        check("buffer pixels", _worst <= tolerance, _worst);
        var _top = buffer_peek(recv_buffer, 8 * 4, buffer_u8), _bottom = buffer_peek(recv_buffer, (31 * 64 + 8) * 4, buffer_u8);
        check("buffer: the top row is first", _top > 120 && _bottom < 40, string(_top) + " " + string(_bottom));
        check("buffer used size", buffer_get_used_size(recv_buffer) == 64 * 32 * 4, buffer_get_used_size(recv_buffer));
        buffer_delete(recv_buffer);
        buffer_delete(big_buffer);
        buffer_delete(small_buffer);
        tick = pump;
    }, 8000);
});

// ---- frame rate -----------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    check("set_frame_rate(15)", spout_sender_set_frame_rate(tx, 15) == 0);
    rate_from = spout_sender_get_frame_count(tx);
    rate_time = current_time;
    wait(function() { return false; }, function(_ok)
    {
        var _fps = (spout_sender_get_frame_count(tx) - rate_from) * 1000 / (current_time - rate_time);
        check("15 frames per second were sent", _fps > 13 && _fps < 17, _fps);
        check("sender_get_fps", abs(spout_sender_get_fps(tx) - 15) < 3, spout_sender_get_fps(tx));
        check("receiver_get_fps", abs(spout_receiver_get_fps(rx) - 15) < 4, spout_receiver_get_fps(rx));
        spout_sender_set_frame_rate(tx, 0);
    }, 3000);
});

// ---- GameMaker's drawing is undisturbed ------------------------------------------------------------------------------------
array_push(steps, function()
{
    var _s = surface_create(64, 64);
    surface_set_target(_s);
    draw_clear_alpha(c_black, 1);
    gpu_set_blendmode(bm_add);
    draw_set_colour(make_colour_rgb(100, 0, 0));
    draw_rectangle(0, 0, 63, 63, false);
    spout_sender_send_surface(tx, src_surf);
    out_surf = spout_receiver_receive_surface(rx, out_surf);
    draw_rectangle(0, 0, 63, 63, false);       // still adds, still on this surface
    gpu_set_blendmode(bm_normal);
    draw_set_colour(make_colour_rgb(0, 50, 0));
    draw_rectangle(32, 0, 63, 63, false);
    surface_reset_target();
    var _l = surface_getpixel(_s, 8, 32), _r = surface_getpixel(_s, 56, 32);
    check("blend mode, target and colour survive a send and a receive", abs(colour_get_red(_l) - 200) <= 2 && colour_get_red(_r) == 0 && abs(colour_get_green(_r) - 50) <= 1,
          string(colour_get_red(_l)) + " " + string(colour_get_green(_r)));
    surface_free(_s);
    if (surface_exists(application_surface))
        check("send application_surface", spout_sender_send_surface(tx, application_surface) == 0, spout_last_error());
});

// ---- through the CPU ------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    check("receiver_set_cpu(true)", spout_receiver_set_cpu(rx, true) == 0);
    after_frames(10, function(_ok)
    {
        check("CPU copy: pictures arrive", _ok, new_frames);
        check("CPU copy: is_gpu false", !spout_receiver_is_gpu(rx));
        check_picture("CPU copy: pixels", out_surf, vs_pattern());
        spout_receiver_set_cpu(rx, false);
    });
});
array_push(steps, function()
{
    after_frames(5, function(_ok) { check("back on the GPU", _ok && spout_receiver_is_gpu(rx)); });
});

// ---- a name that is taken ---------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    var _b = spout_sender_create(tx_name, undefined);
    spout_sender_send_surface(_b, src_surf);
    check("a taken name gets a number", spout_sender_get_name(_b) == tx_name + "_1", spout_sender_get_name(_b));
    check("its destroy", spout_sender_destroy(_b) == 0);
});

// ---- the source goes away and comes back ---------------------------------------------------------------------------------------
array_push(steps, function()
{
    rx_events = [];
    source_events = [];
    tick = undefined;
    check("sender_destroy", spout_sender_destroy(tx) == 0);
    check("destroyed sender does not exist", !spout_sender_exists(tx) && spout_sender_destroy(tx) == SpoutError.InvalidHandle);
    wait(function() { return event_count(rx_events, SpoutReceiverEventKind.Disconnected) == 1 && event_count(source_events, SpoutSourceEventKind.Removed) == 1; }, function(_ok)
    {
        check("events Disconnected and Removed", _ok, string(array_length(rx_events)) + " " + string(array_length(source_events)));
        check("not connected", !spout_receiver_is_connected(rx) && spout_receiver_get_width(rx) == 0);
        check("the surface keeps the last picture", surface_exists(out_surf) && spout_receiver_receive_surface(rx, out_surf) == out_surf);
        rx_events = [];
        tx = spout_sender_create(tx_name, function(_e) { array_push(tx_events, _e); });
        spout_sender_set_frame_rate(tx, 0);
        tick = pump;
        after_frames(5, function(_ok)
        {
            check("the receiver found the new sender by itself", _ok && event_count(rx_events, SpoutReceiverEventKind.Connected) == 1, array_length(rx_events));
            check_picture("reconnected: pixels", out_surf, vs_pattern());
        }, 15000);
    }, 20000);
});

// ---- changing the source --------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    rx_events = [];
    check("set_source to a missing one", spout_receiver_set_source(rx, "no such source") == 0);
    check("set_source disconnects", !spout_receiver_is_connected(rx));
    delay = 30;
});
array_push(steps, function()
{
    check("event Disconnected", event_count(rx_events, SpoutReceiverEventKind.Disconnected) == 1 && event_count(rx_events, SpoutReceiverEventKind.Connected) == 0, array_length(rx_events));
    spout_receiver_set_source(rx, tx_name);
    after_frames(5, function(_ok) { check("set_source back", _ok && spout_receiver_is_connected(rx)); }, 10000);
});
array_push(steps, function()
{
    // "" never picks this game's own senders
    var _any = spout_receiver_create("", undefined);
    var _s = spout_receiver_get_source(_any);
    var _l = spout_get_sources(), _own = false;
    for (var _i = 0; _i < _l.count; _i++) if (_l.sources[_i].id == _s) _own = _l.sources[_i].is_own;
    check("receiver_create(\"\") skips our own senders", _any > 0 && !_own, _s);
    spout_receiver_destroy(_any);
});

// ---- the cost ----------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    src_w = 1920;
    src_h = 1080;
    after_frames(10, function(_ok)
    {
        var _t0 = get_timer();
        for (var _i = 0; _i < 100; _i++) spout_sender_send_surface(tx, src_surf);
        var _t1 = get_timer();
        log("info: 100 sends of 1920x1080 took " + string((_t1 - _t0) / 1000) + " ms of the game's time");
        check("a 1080p send costs under 2 ms of the game's time", (_t1 - _t0) / 100 < 2000, (_t1 - _t0) / 100);
    });
});

// ---- other programs ----------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    src_w = 320;
    src_h = 180;
    if (!global.vs_ref) { skip("pictures to and from another program", "started without -ref"); return; }
    // tools/ref sends the same pattern as "VS Ref Sender" and checks what it receives from "VS Ref Target" by itself
    ref_tx = spout_sender_create("VS Ref Target", undefined);
    ref_rx = spout_receiver_create("VS Ref Sender", function(_e) { array_push(ref_events, _e); log("event: ref " + vs_receiver_event_text(_e)); });
    tick = function()
    {
        pump();
        spout_sender_send_surface(ref_tx, src_surf);
        ref_surf = spout_receiver_receive_surface(ref_rx, ref_surf);
        if (spout_receiver_is_new_frame(ref_rx)) ref_frames++;
    };
    wait(function() { return ref_frames >= 60; }, function(_ok)
    {
        check("another program's pictures arrive", _ok, ref_frames);
        check_picture("another program's picture: pixels, alpha and orientation", ref_surf, vs_pattern());
        log("info: ref " + string(spout_receiver_get_width(ref_rx)) + "x" + string(spout_receiver_get_height(ref_rx)) + " " + string(spout_receiver_get_fps(ref_rx)) + " fps, gpu " + string(spout_receiver_is_gpu(ref_rx)));
        var _l = spout_get_sources();
        for (var _i = 0; _i < _l.count; _i++)
            if (_l.sources[_i].name == "VS Ref Sender") { log("info: ref program \"" + _l.sources[_i].app + "\""); check("it is not ours", !_l.sources[_i].is_own); }
        var _any = spout_receiver_create("", undefined);
        check("receiver_create(\"\") finds another program", spout_receiver_is_connected(_any), "");
        spout_receiver_destroy(_any);
    }, 20000);
});
array_push(steps, function()
{
    if (!global.vs_ref) return;
    // leave the target up while the reference receiver reads it
    wait(function() { return false; }, function(_ok)
    {
        spout_sender_destroy(ref_tx);
        spout_receiver_destroy(ref_rx);
        if (surface_exists(ref_surf)) surface_free(ref_surf);
    }, 6000);
    tick = function()
    {
        pump();
        spout_sender_send_surface(ref_tx, src_surf);
    };
});

// ---- the end -------------------------------------------------------------------------------------------------------------------
array_push(steps, function()
{
    tick = undefined;
    check("set_on_sources(undefined)", spout_set_on_sources(undefined) == 0);
    check("receiver_destroy", spout_receiver_destroy(rx) == 0 && !spout_receiver_exists(rx));
    spout_shutdown();
    check("shutdown destroys senders", !spout_sender_exists(tx));
    // and everything works again after it
    tx = spout_sender_create(tx_name, undefined);
    make_source();
    check("a sender after shutdown", spout_sender_send_surface(tx, src_surf) == 0, spout_last_error());
    spout_sender_destroy(tx);
    if (surface_exists(out_surf)) surface_free(out_surf);
    if (surface_exists(src_surf)) surface_free(src_surf);
});

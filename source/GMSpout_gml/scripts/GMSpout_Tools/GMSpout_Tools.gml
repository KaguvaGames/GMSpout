// GMSpout: pictures in and out. Senders and receivers themselves are made with spout_sender_create / spout_receiver_create.
// These four are GML because they work on surfaces: they make the surface the render target and GMSpout takes it from there.

/// @func spout_sender_send_surface(sender, surface)
/// @desc Sends a surface as the sender's next frame. Call it once per frame, for example in Post Draw with
/// application_surface. Above the frame rate limit it does nothing and returns Ok.
/// @param {Real} _sender
/// @param {Id.Surface} _surface
/// @returns {Real} SpoutError
function spout_sender_send_surface(_sender, _surface)
{
    if (!spout_available()) return SpoutError.Unsupported;
    if (!surface_exists(_surface)) return SpoutError.InvalidArgument;
    var _due = __spout_sender_begin(_sender);
    if (_due <= 0) return _due;
    __spout_graphics();
    surface_set_target(_surface);
    var _r = __spout_sender_send_target(_sender);
    surface_reset_target();
    return _r;
}

/// @func spout_sender_send_buffer(sender, buffer, width, height)
/// @desc Sends pixels from a buffer: width * height * 4 bytes, R G B A, the top row first (what buffer_get_surface
/// gives for a surface_rgba8unorm surface). spout_sender_send_surface is much faster for surfaces.
/// @param {Real} _sender
/// @param {Id.Buffer} _buffer
/// @param {Real} _width
/// @param {Real} _height
/// @returns {Real} SpoutError
function spout_sender_send_buffer(_sender, _buffer, _width, _height)
{
    if (!spout_available()) return SpoutError.Unsupported;
    if (!buffer_exists(_buffer)) return SpoutError.InvalidArgument;
    var _due = __spout_sender_begin(_sender);
    if (_due <= 0) return _due;
    __spout_graphics();
    return __spout_sender_send_pixels(_sender, _buffer, _width, _height);
}

/// @func spout_receiver_receive_surface(receiver, surface)
/// @desc Draws the source's newest picture into a surface and returns it. Makes the surface when it does not exist (start
/// with -1) and makes it again when the picture's size changes, so always keep what it returns:
///     surf = spout_receiver_receive_surface(receiver, surf);
///     if (surface_exists(surf)) draw_surface(surf, 0, 0);
/// While there is no picture the surface stays as it is. spout_receiver_is_new_frame tells if this call brought a new one.
/// @param {Real} _receiver
/// @param {Id.Surface} _surface
/// @returns {Id.Surface}
function spout_receiver_receive_surface(_receiver, _surface)
{
    if (!spout_available()) return _surface;
    __spout_graphics();
    var _new = __spout_receiver_poll(_receiver);
    if (_new < 0) return _surface;
    var _w = spout_receiver_get_width(_receiver), _h = spout_receiver_get_height(_receiver);
    if (_w <= 0 || _h <= 0) return _surface;
    var _hdr = spout_receiver_get_format(_receiver) == SpoutFormat.Rgba16Float && surface_format_is_supported(surface_rgba16float);
    var _format = _hdr ? surface_rgba16float : surface_rgba8unorm;
    var _exists = surface_exists(_surface);
    if (_exists && (surface_get_width(_surface) != _w || surface_get_height(_surface) != _h || surface_get_format(_surface) != _format))
    {
        surface_free(_surface);
        _exists = false;
    }
    if (!_exists) _surface = surface_create(_w, _h, _format);
    else if (_new == 0) return _surface;
    surface_set_target(_surface);
    __spout_receiver_draw_target(_receiver);
    surface_reset_target();
    return _surface;
}

/// @func spout_receiver_receive_buffer(receiver, buffer)
/// @desc Writes the source's newest picture into a buffer: width * height * 4 bytes, R G B A, the top row first. Slow:
/// the game waits for the graphics card; use it for analysing a picture, not for showing it.
/// Ask spout_receiver_get_width / _height for the size first (0 while there is no picture).
/// @param {Real} _receiver
/// @param {Id.Buffer} _buffer
/// @returns {Real} 1 when a new picture was written, 0 when there is no newer one (nothing written), or a SpoutError (< 0)
function spout_receiver_receive_buffer(_receiver, _buffer)
{
    if (!spout_available()) return SpoutError.Unsupported;
    if (!buffer_exists(_buffer)) return SpoutError.InvalidArgument;
    __spout_graphics();
    var _new = __spout_receiver_poll(_receiver);
    if (_new <= 0) return _new;
    var _r = __spout_receiver_read_pixels(_receiver, _buffer);
    if (_r < 0) return _r;
    buffer_set_used_size(_buffer, spout_receiver_get_width(_receiver) * spout_receiver_get_height(_receiver) * 4);
    return 1;
}

/// @func spout_available()
/// @desc true on the platforms GMSpout exists on. Elsewhere its functions do nothing.
/// @returns {Bool}
function spout_available()
{
    static _yes = (os_type == os_windows && os_browser == browser_not_a_browser);
    return _yes;
}

/// @ignore Gives GMSpout the game's graphics device, once
function __spout_graphics()
{
    static _done = false;
    if (_done) return;
    if (os_type != os_windows) { _done = true; return; }
    var _info = os_get_info();
    var _device = _info[? "video_d3d11_device"], _context = _info[? "video_d3d11_context"];
    ds_map_destroy(_info);
    if (is_undefined(_device) || is_undefined(_context)) return;
    _done = (__spout_set_graphics(int64(_device), int64(_context)) == SpoutError.Ok);
}

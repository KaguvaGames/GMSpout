/**
 * @function_partial spout_get_version
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial spout_is_supported
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_last_error_code
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_last_error
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial spout_get_graphics
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial spout_shutdown
 * @function_end
 */

/**
 * @function_partial spout_get_sources
 * @returns {Struct.SpoutSourceList}
 * @function_end
 */

/**
 * @function_partial spout_set_on_sources
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_create
 * @param {String} name
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_destroy
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_exists
 * @param {Real} sender
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_name
 * @param {Real} sender
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial spout_sender_set_alpha
 * @param {Real} sender
 * @param {Real} mode
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_set_format
 * @param {Real} sender
 * @param {Real} format
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_set_size
 * @param {Real} sender
 * @param {Real} width
 * @param {Real} height
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_set_frame_rate
 * @param {Real} sender
 * @param {Real} fps
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_width
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_height
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_frame_count
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_fps
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_sender_get_receiver_count
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_create
 * @param {String} source
 * @param {Function} [callback]
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_destroy
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_exists
 * @param {Real} receiver
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_receiver_set_source
 * @param {Real} receiver
 * @param {String} source
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_source
 * @param {Real} receiver
 * @returns {String}
 * @function_end
 */

/**
 * @function_partial spout_receiver_is_connected
 * @param {Real} receiver
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_width
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_height
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_format
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_is_new_frame
 * @param {Real} receiver
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_frame_count
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_get_fps
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial spout_receiver_is_gpu
 * @param {Real} receiver
 * @returns {Bool}
 * @function_end
 */

/**
 * @function_partial spout_receiver_set_cpu
 * @param {Real} receiver
 * @param {Bool} enable
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_set_graphics
 * @param {Real} device
 * @param {Real} context
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_sender_begin
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_sender_send_target
 * @param {Real} sender
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_sender_send_pixels
 * @param {Real} sender
 * @param {Buffer} buffer
 * @param {Real} width
 * @param {Real} height
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_receiver_poll
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_receiver_draw_target
 * @param {Real} receiver
 * @returns {Real}
 * @function_end
 */

/**
 * @function_partial __spout_receiver_read_pixels
 * @param {Real} receiver
 * @param {Buffer} buffer
 * @returns {Real}
 * @function_end
 */

/**
 * @struct_partial SpoutSource
 * @member {String} id
 * @member {String} name
 * @member {String} app
 * @member {Real} width
 * @member {Real} height
 * @member {Real} format
 * @member {Bool} is_own
 * @struct_end
 */

/**
 * @struct_partial SpoutSourceEvent
 * @member {Real} kind
 * @member {String} id
 * @member {String} name
 * @member {String} app
 * @member {Real} width
 * @member {Real} height
 * @member {Bool} is_own
 * @struct_end
 */

/**
 * @struct_partial SpoutReceiverEvent
 * @member {Real} receiver
 * @member {Real} kind
 * @member {String} id
 * @member {String} name
 * @member {String} app
 * @member {Real} width
 * @member {Real} height
 * @member {Real} format
 * @member {Real} error
 * @member {String} message
 * @struct_end
 */

/**
 * @struct_partial SpoutSenderEvent
 * @member {Real} sender
 * @member {Real} kind
 * @member {String} name
 * @member {Real} receivers
 * @member {Real} error
 * @member {String} message
 * @struct_end
 */

/**
 * @struct_partial SpoutSourceList
 * @member {Real} error
 * @member {Real} count
 * @member {Array[Struct.SpoutSource]} sources
 * @struct_end
 */

/**
 * @enum_partial SpoutError
 * @member Ok
 * @member InvalidHandle
 * @member InvalidArgument
 * @member Unsupported
 * @member NoGraphics
 * @member NotConnected
 * @member NoFrame
 * @member GraphicsFailed
 * @member RegisterFailed
 * @member BufferTooSmall
 * @member RuntimeMissing
 * @enum_end
 */

/**
 * @enum_partial SpoutAlpha
 * @member Keep
 * @member Opaque
 * @member Premultiply
 * @member Unpremultiply
 * @enum_end
 */

/**
 * @enum_partial SpoutFormat
 * @member Bgra8
 * @member Rgba8
 * @member Rgba16Float
 * @member Other
 * @enum_end
 */

/**
 * @enum_partial SpoutReceiverEventKind
 * @member Connected
 * @member Disconnected
 * @member Changed
 * @member Failed
 * @enum_end
 */

/**
 * @enum_partial SpoutSenderEventKind
 * @member Started
 * @member ReceiversChanged
 * @member Failed
 * @enum_end
 */

/**
 * @enum_partial SpoutSourceEventKind
 * @member Added
 * @member Removed
 * @member Changed
 * @enum_end
 */


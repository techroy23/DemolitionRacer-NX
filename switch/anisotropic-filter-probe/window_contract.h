/* Included after the platform NWindow declaration. Connection alone is not
 * producer ownership; native-window creation connects before any buffers. */
static int anisotropic_probe_window_available(const NWindow *window)
{
    return window && nwindowIsValid((NWindow *)window) && !window->slots_configured &&
        !window->slots_requested && !window->crop.left &&
        !window->crop.top && !window->crop.right && !window->crop.bottom &&
        !window->transform && !window->sticky_transform;
}

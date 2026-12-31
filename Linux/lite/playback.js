// Explicit YouTube compatibility mode. Never rewrite media URLs, player
// responses or ad filters. Leave non-MSE video APIs alone.
(() => {
    const mse = window.MediaSource;
    if (typeof mse?.isTypeSupported !== 'function') return;
    const supports = mse.isTypeSupported.bind(mse);
    if (!supports('video/mp4; codecs="avc1.42E01E"')) return;
    mse.isTypeSupported = function(type) {
        if (typeof type === 'string' && /^\s*video\//i.test(type) &&
            /\b(?:vp0?9|av01)\b/i.test(type)) return false;
        return supports(type);
    };
})();

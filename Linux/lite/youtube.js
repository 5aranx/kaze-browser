// Runs at document start in YouTube's page world, before player setup.
(() => {
    const fields = ['adPlacements', 'playerAds', 'adSlots', 'adBreakHeartbeatParams'];
    const parse = JSON.parse;
    const hasAds = /"(?:adPlacements|playerAds|adSlots|adBreakHeartbeatParams)\\?"\s*:/;
    function clean(value, depth = 0) {
        if (!value || typeof value !== 'object') return value;
        for (const item of Array.isArray(value) ? value : [value]) {
            if (!item || typeof item !== 'object') continue;
            for (const key of fields) {
                if (Object.hasOwn(item, key)) Reflect.deleteProperty(item, key);
            }
            // Only follow player envelopes, never walk the full video catalog.
            if (depth >= 3) continue;
            for (const owner of [item, item.args, item.playerConfig?.args, item.config?.args]) {
                if (!owner || typeof owner !== 'object') continue;
                for (const key of ['playerResponse', 'ytInitialPlayerResponse', 'player_response', 'raw_player_response']) {
                    if (!Object.hasOwn(owner, key)) continue;
                    const player = owner[key];
                    if (typeof player === 'string') {
                        if (hasAds.test(player)) Reflect.set(owner, key, text(player, depth + 1));
                    } else clean(player, depth + 1);
                }
            }
        }
        return value;
    }
    // Inline watch-page bootstrap. Keep the original media URLs and player config.
    for (const name of ['ytInitialPlayerResponse', 'playerResponse']) {
        let value = clean(window[name]);
        if (Object.getOwnPropertyDescriptor(window, name)?.configurable === false) continue;
        Object.defineProperty(window, name, {
            configurable: true, enumerable: true,
            get: () => value, set: next => { value = clean(next); }
        });
    }
    JSON.parse = function(...args) {
        const value = Reflect.apply(parse, this, args);
        return typeof args[0] === 'string' && hasAds.test(args[0]) ? clean(value) : value;
    };
    // Subsequent videos can arrive through Fetch or XMLHttpRequest, without
    // navigation. Leave binary responses, streams and unrelated endpoints alone.
    const endpoint = /^https?:\/\/(?:(?:[\w-]+\.)*youtube(?:-nocookie)?\.com|youtubei\.googleapis\.com)\/(?:youtubei\/v1\/)?(?:player|playlist|get_watch|watch|next|reel\/reel_item_watch)\/?(?:[?#]|$)/;
    function text(value, depth = 0) {
        if (typeof value !== 'string' || !hasAds.test(value)) return value;
        const prefix = value.startsWith(")]}'") ? value.slice(0, value.indexOf('\n') + 1) : '';
        try { return prefix + JSON.stringify(clean(parse(value.slice(prefix.length)), depth)); }
        catch { return value; }
    }
    for (const method of ['json', 'text']) {
        const original = Response.prototype[method];
        Response.prototype[method] = function(...args) {
            const result = Reflect.apply(original, this, args);
            return endpoint.test(this.url) ? result.then(method === 'json' ? clean : text) : result;
        };
    }
    for (const key of ['response', 'responseText']) {
        const proto = XMLHttpRequest.prototype;
        const desc = Object.getOwnPropertyDescriptor(proto, key);
        if (!desc?.configurable || !desc.get) continue;
        Object.defineProperty(proto, key, {...desc, get() {
            const value = desc.get.call(this);
            if (this.readyState !== 4 || !endpoint.test(this.responseURL)) return value;
            return this.responseType === 'json' ? clean(value) : text(value);
        }});
    }
})();

// Runs at document start in YouTube's page world, before player setup.
(() => {
    const fields = ['adPlacements', 'playerAds', 'adSlots', 'adBreakHeartbeatParams'];
    const parse = JSON.parse;
    function clean(value) {
        if (!value || typeof value !== 'object') return value;
        for (const item of Array.isArray(value) ? value : [value]) {
            if (!item || typeof item !== 'object') continue;
            for (const player of [item, item.playerResponse, item.ytInitialPlayerResponse]) {
                if (!player || typeof player !== 'object') continue;
                for (const key of fields) {
                    if (Object.hasOwn(player, key)) Reflect.deleteProperty(player, key);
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
    const hasAds = /"(?:adPlacements|playerAds|adSlots|adBreakHeartbeatParams)"\s*:/;
    JSON.parse = function(...args) {
        const value = Reflect.apply(parse, this, args);
        return typeof args[0] === 'string' && hasAds.test(args[0]) ? clean(value) : value;
    };
    // Subsequent videos can arrive through Fetch or XMLHttpRequest, without
    // navigation. Leave binary responses, streams and unrelated endpoints alone.
    const endpoint = /\/(?:player|playlist|get_watch|watch)(?:\?|$)/;
    function text(value) {
        if (typeof value !== 'string' || !hasAds.test(value)) return value;
        const prefix = value.startsWith(")]}'") ? value.slice(0, value.indexOf('\n') + 1) : '';
        try { return prefix + JSON.stringify(clean(parse(value.slice(prefix.length)))); }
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

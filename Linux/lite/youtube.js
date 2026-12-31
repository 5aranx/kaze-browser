// Runs at document start in YouTube's page world, before player setup.
(() => {
    const fields = ['adPlacements', 'playerAds', 'adSlots', 'adBreakHeartbeatParams'];
    const parse = JSON.parse;
    const hasAds = /"(?:adPlacements|playerAds|adSlots|adBreakHeartbeatParams)\\?"\s*:/;
    // Feed ads are separate from player ads. Visit only known feed containers,
    // never video descriptions, comments, tracking data or media URLs.
    const feedAd = /"(?:adSlotRenderer|inFeedAdLayoutRenderer|promotedSparklesWebRenderer|displayAdRenderer|promotedVideoRenderer|compactPromotedVideoRenderer|promotedSparklesTextSearchRenderer|adSlotViewModel)"\s*:/;
    // One negative scan for the common case of ad-free JSON.
    const adMarker = new RegExp(hasAds.source + '|' + feedAd.source);
    const containers = new Set(['contents', 'items', 'results', 'tabs', 'tabRenderer', 'content',
        'twoColumnBrowseResultsRenderer', 'singleColumnBrowseResultsRenderer',
        'twoColumnSearchResultsRenderer', 'primaryContents', 'sectionListRenderer',
        'itemSectionRenderer', 'richGridRenderer', 'richSectionRenderer', 'richShelfRenderer',
        'twoColumnWatchNextResults', 'secondaryResults', 'onResponseReceivedActions',
        'onResponseReceivedEndpoints', 'onResponseReceivedCommands', 'continuationItems',
        'appendContinuationItemsAction', 'reloadContinuationItemsCommand', 'continuationContents',
        'richGridContinuation', 'sectionListContinuation', 'itemSectionContinuation']);
    function promoted(row) {
        const card = row?.richItemRenderer?.content ?? row;
        return !!(card?.adSlotRenderer || card?.inFeedAdLayoutRenderer ||
            card?.promotedSparklesWebRenderer || card?.displayAdRenderer ||
            card?.promotedVideoRenderer || card?.compactPromotedVideoRenderer ||
            card?.promotedSparklesTextSearchRenderer || card?.adSlotViewModel);
    }
    function feed(node, depth = 0, edits) {
        if (!node || typeof node !== 'object' || depth > 20) return node;
        if (Array.isArray(node)) {
            // Compact in place. Splicing once per ad repeatedly shifts the
            // same recommendations and creates an array for each deletion.
            let write = 0;
            for (let i = 0; i < node.length; ++i) {
                const row = node[i];
                if (promoted(row)) continue;
                if (write !== i) node[write] = row;
                ++write;
                feed(row, depth + 1, edits);
            }
            if (write !== node.length) {
                node.length = write;
                if (edits) edits.changed = true;
            }
        } else {
            for (const key of Object.keys(node))
                if (containers.has(key)) feed(node[key], depth + 1, edits);
        }
        return node;
    }
    // Some clients render a sponsored lockup without an ad-slot wrapper.
    // Observe only new metadata, never match the title of an ordinary video.
    const badge = '.yt-content-metadata-view-model__metadata-text, .yt-badge-shape__text, ytd-badge-supported-renderer, .badge-style-type-ad';
    function mark(label) {
        label.toggleAttribute('data-kaze-sponsored', /^(?:Sponsored|Ad)$/i.test(label.textContent.trim()));
    }
    new MutationObserver(changes => {
        // Setting textContent replaces the text node (childList), while
        // editing it in place emits characterData. Neither needs a subtree
        // scan. A removal can also invalidate a previously sponsored label.
        if (changes.length === 1) {
            const {type, target, addedNodes} = changes[0];
            if (type === 'characterData' || addedNodes.length === 0 ||
                    (addedNodes.length === 1 && addedNodes[0].nodeType === 3)) {
                const parent = target.nodeType === 1 ? target : target.parentElement;
                const label = parent?.isConnected && parent.closest(badge);
                if (label) mark(label);
                return;
            }
        }
        // A single insertion can generate hundreds of nested change records.
        // Scan each new subtree once, in this microtask, before the next paint.
        let roots, parents, labels, previousParent, skip;
        for (const change of changes) {
            const parent = change.target.nodeType === 1 ? change.target : change.target.parentElement;
            // Timecodes and captions change throughout playback. They never
            // contain feed cards. Keep processing other records in this batch.
            // A caption can update several text nodes with the same parent.
            // Cache only for this synchronous batch so reparenting stays safe.
            // Children of a newly inserted element are already covered by
            // that root's final scan, including labels changed in this batch.
            if (roots?.has(parent)) {
                for (const node of change.addedNodes)
                    if (node.nodeType === 1 && node.isConnected) roots.add(node);
                continue;
            }
            if (parent !== previousParent) {
                previousParent = parent;
                skip = parent?.closest?.('.ytp-time-display, .ytp-caption-window-container, .ytp-progress-bar');
            }
            if (skip) continue;
            if (!roots) {
                roots = new Set();
                parents = new Set();
                labels = new Set();
            }
            if (parent?.isConnected) parents.add(parent);
            for (const node of change.addedNodes) {
                if (node.nodeType === 1 && node.isConnected) roots.add(node);
            }
        }
        if (!roots) return;
        // If a whole card was just inserted, its descendants are included
        // in the root scan below. Avoid walking their ancestry twice.
        for (const parent of parents) {
            if (roots.has(parent)) continue;
            const label = parent.closest(badge);
            if (label) labels.add(label);
        }
        outer: for (const root of roots) {
            if (roots.size > 1) {
                for (let p = root.parentElement; p; p = p.parentElement)
                    if (roots.has(p)) continue outer;
            }
            if (root.matches(badge)) labels.add(root);
            if (root.childElementCount)
                for (const item of root.querySelectorAll(badge)) labels.add(item);
        }
        for (const label of labels) mark(label);
    }).observe(document, {subtree: true, childList: true, characterData: true});
    function clean(value, depth = 0, edits) {
        if (!value || typeof value !== 'object') return value;
        for (const item of Array.isArray(value) ? value : [value]) {
            if (!item || typeof item !== 'object') continue;
            for (const key of fields) {
                if (!Object.hasOwn(item, key)) continue;
                if (Reflect.deleteProperty(item, key) && edits) edits.changed = true;
            }
            // Only follow player envelopes, never walk the full video catalog.
            if (depth >= 3) continue;
            for (const owner of [item, item.args, item.playerConfig?.args, item.config?.args]) {
                if (!owner || typeof owner !== 'object') continue;
                for (const key of ['playerResponse', 'ytInitialPlayerResponse', 'player_response', 'raw_player_response']) {
                    if (!Object.hasOwn(owner, key)) continue;
                    const player = owner[key];
                    if (typeof player === 'string') {
                        if (!hasAds.test(player)) continue;
                        const filtered = rewrite(player, depth + 1);
                        if (filtered !== player && Reflect.set(owner, key, filtered) && edits) edits.changed = true;
                    } else clean(player, depth + 1, edits);
                }
            }
        }
        return value;
    }
    // Inline watch-page bootstrap. Keep the original media URLs and player config.
    for (const name of ['ytInitialPlayerResponse', 'playerResponse', 'ytInitialData']) {
        const filter = name === "ytInitialData" ? feed : clean;
        let value = filter(window[name]);
        if (Object.getOwnPropertyDescriptor(window, name)?.configurable === false) continue;
        Object.defineProperty(window, name, {
            configurable: true, enumerable: true,
            get: () => value, set: next => { value = filter(next); }
        });
    }
    JSON.parse = function(input, reviver) {
        const value = parse(input, reviver);
        if (!value || typeof value !== 'object' || typeof input !== 'string' || !adMarker.test(input)) return value;
        return filterResponse(value);
    };
    // Subsequent videos can arrive through Fetch or XMLHttpRequest, without
    // navigation. Leave binary responses, streams and unrelated endpoints alone.
    const endpoint = /^https?:\/\/(?:(?:[\w-]+\.)*youtube(?:-nocookie)?\.com|youtubei\.googleapis\.com)\/(?:youtubei\/v1\/)?(?:browse|search|player|playlist|get_watch|watch|next|reel\/reel_item_watch)\/?(?:[?#]|$)/;
    function filterResponse(value) {
        return feed(clean(value));
    }
    function text(value) {
        return typeof value === 'string' && adMarker.test(value) ? rewrite(value, 0) : value;
    }
    function rewrite(value, depth) {
        const prefix = value.startsWith(")]}'") ? value.slice(0, value.indexOf('\n') + 1) : '';
        try {
            // A marker in unrelated metadata must not cause a second large
            // string allocation or change untouched response bytes.
            const edits = {changed: false};
            const data = parse(value.slice(prefix.length));
            feed(clean(data, depth, edits), 0, edits);
            return edits.changed ? prefix + JSON.stringify(data) : value;
        } catch { return value; }
    }
    for (const method of ['json', 'text']) {
        const original = Response.prototype[method];
        Response.prototype[method] = function(...args) {
            const result = Reflect.apply(original, this, args);
            return endpoint.test(this.url) ? result.then(method === 'json' ? filterResponse : text) : result;
        };
    }
    for (const key of ['response', 'responseText']) {
        const proto = XMLHttpRequest.prototype;
        const desc = Object.getOwnPropertyDescriptor(proto, key);
        if (!desc?.configurable || !desc.get) continue;
        Object.defineProperty(proto, key, {...desc, get() {
            const value = desc.get.call(this);
            if (this.readyState !== 4 || !endpoint.test(this.responseURL)) return value;
            return this.responseType === 'json' ? filterResponse(value) : text(value);
        }});
    }
})();

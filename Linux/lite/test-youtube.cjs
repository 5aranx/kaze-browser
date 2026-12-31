// Run with node test-youtube.cjs. WebKit DOM coverage lives in test.sh.
'use strict';
const assert = require('node:assert/strict');
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const vm = require('node:vm');

const api = 'https://www.youtube.com/youtubei/v1/';
const media = {
    videoDetails: {videoId: 'abc', title: 'Sponsored'},
    streamingData: {formats: [{url: 'https://media.invalid/clip?adSlots=1'}]},
    playabilityStatus: {status: 'OK'}
};
const adPlayer = () => ({
    ...structuredClone(media), playerAds: [{}], adSlots: [{}],
    adPlacements: [{}], adBreakHeartbeatParams: 'heartbeat'
});
const organic = [{videoRenderer: {title: 'Sponsored'}}, {continuationItemRenderer: {token: 'next'}}];
function cards() {
    return [
        {richItemRenderer: {content: {adSlotRenderer: {}}}},
        structuredClone(organic[0]), {inFeedAdLayoutRenderer: {}},
        {promotedSparklesWebRenderer: {}}, {displayAdRenderer: {}},
        {promotedVideoRenderer: {}}, {adSlotViewModel: {}}, structuredClone(organic[1])
    ];
}
const continuation = items => ({
    onResponseReceivedActions: [{appendContinuationItemsAction: {continuationItems: items}}]
});

// The network mocks use the original parser, independently of the page's JSON.parse hook.
class Response {
    constructor(url, body) { this.url = url; this.body = body; }
    async json() { return JSON.parse(this.body); }
    async text() { return this.body; }
}
class XMLHttpRequest {
    constructor(url, body, type = '') {
        this.responseURL = url;
        this.responseType = type;
        this.readyState = 4;
        this.body = body;
    }
    get responseText() { return this.body; }
    get response() { return this.body; }
}
let mutations;
const page = vm.createContext({
    ytInitialPlayerResponse: adPlayer(), XMLHttpRequest, Response,
    document: {}, MutationObserver: class { constructor(fn) { mutations = fn; } observe() {} }
});
page.window = page;
vm.runInContext(readFileSync(join(__dirname, 'youtube.js'), 'utf8'), page);
const pageParse = vm.runInContext('JSON.parse', page);
// Normalize prototype differences across the vm boundary without re-running page hooks.
const plain = obj => JSON.parse(JSON.stringify(obj));

async function check() {
    // YouTube inserts nested card trees and then reuses their labels.
    let scans = 0;
    const marks = [];
    const root = {nodeType: 1, isConnected: true, childElementCount: 1,
        matches: () => false, closest: () => null,
        querySelectorAll: () => { scans++; return [label]; }};
    let nestedLookups = 0;
    const branch = {...root, parentElement: root, closest: () => { nestedLookups++; return null; }};
    const label = {...root, parentElement: branch, childElementCount: 0,
        textContent: 'Sponsored', closest: selector => selector.includes("badge") ? label : null, matches: () => true,
        toggleAttribute: (name, on) => marks.push([name, on])};
    let clockChecks = 0;
    const clock = {...root, closest: selector => {
        clockChecks++;
        return selector.includes(".ytp-time-display") ? clock : null;
    }};
    mutations(Array.from({length: 30}, () => ({target: clock, addedNodes: [branch]})));
    assert.equal(clockChecks, 1);
    assert.equal(scans, 0);
    mutations([{target: clock, addedNodes: [{...root}]},
               {target: page.document, addedNodes: [root]},
               {target: root, addedNodes: [branch]},
               {target: branch, addedNodes: [label]}]);
    assert.equal(scans, 1);
    assert.equal(nestedLookups, 0);
    assert.deepEqual(marks, [['data-kaze-sponsored', true]]);
    label.textContent = 'Regular channel';
    mutations([{target: label, addedNodes: []}]);
    assert.deepEqual(marks[1], ['data-kaze-sponsored', false]);
    const edit = {type: 'characterData', target: {parentElement: label}};
    label.textContent = 'Ad';
    mutations([edit]);
    label.textContent = 'Adventures';
    mutations([edit]);
    mutations([{type: 'characterData', target: {parentElement: null}}]);
    assert.deepEqual(marks.slice(2), [['data-kaze-sponsored', true], ['data-kaze-sponsored', false]]);
    assert.equal(scans, 1);

    label.textContent = 'Sponsored';
    mutations([{type: 'childList', target: label, addedNodes: [{nodeType: 3}]}]);
    label.textContent = '';
    mutations([{type: 'childList', target: label, addedNodes: []}]);
    assert.deepEqual(marks.slice(4), [['data-kaze-sponsored', true], ['data-kaze-sponsored', false]]);
    assert.equal(scans, 1);
    // Element replacements must still scan new nested cards.
    label.textContent = 'Ad';
    mutations([{type: 'childList', target: page.document, addedNodes: [root]}]);
    assert.equal(scans, 2);
    assert.deepEqual(marks[6], ['data-kaze-sponsored', true]);
    assert.deepEqual(page.ytInitialPlayerResponse, media);
    page.playerResponse = adPlayer();
    assert.deepEqual(page.playerResponse, media);
    const nested = {playerConfig: {args: {player_response: JSON.stringify(adPlayer())}}};
    const nestedResult = pageParse(JSON.stringify(nested));
    assert.deepEqual(JSON.parse(nestedResult.playerConfig.args.player_response), media);
    const next = [{playerResponse: adPlayer()}, {config: {args: {raw_player_response: adPlayer()}}}];
    assert.deepEqual(plain(pageParse(JSON.stringify(next))),
        [{playerResponse: media}, {config: {args: {raw_player_response: media}}}]);
    assert.equal(pageParse('{"n":1}', (k,v) => k === 'n' ? v + 1 : v).n, 2);
    assert.throws(() => pageParse('{'), {name:'SyntaxError'});

    page.ytInitialData = {contents: {richGridRenderer: {contents: cards()}}};
    assert.deepEqual(page.ytInitialData.contents.richGridRenderer.contents, organic);
    const feed = JSON.stringify(continuation(cards()));
    assert.deepEqual(plain(pageParse(feed)), continuation(organic));
    for (const route of ['browse', 'search', 'next']) {
        const url = api + route + '?prettyPrint=false';
        assert.deepEqual(await new Response(url, feed).json(), continuation(organic));
        assert.deepEqual(JSON.parse(new XMLHttpRequest(url, feed).responseText), continuation(organic));
    }

    // Check each marker in isolation so another ad key cannot mask a missing match.
    for (const key of ['compactPromotedVideoRenderer', 'promotedSparklesTextSearchRenderer']) {
        const ad = {richItemRenderer: {content: {[key]: {}}}};
        const rows = [ad, ad, organic[0], ad, organic[1], ad];
        const body = JSON.stringify(continuation(rows));
        assert.deepEqual(plain(pageParse(body)), continuation(organic));
        assert.deepEqual(JSON.parse(await new Response(api + 'search', body).text()), continuation(organic));
        page.ytInitialData = continuation(rows);
        assert.equal(page.ytInitialData.onResponseReceivedActions[0].appendContinuationItemsAction.continuationItems, rows);
        assert.deepEqual(rows, organic);
        assert.equal(rows[0], organic[0]);
    }

    const data = JSON.stringify(adPlayer());
    const prefix = ")]}'\n";
    for (const url of [api + 'player?key=test', api + 'reel/reel_item_watch',
            'https://m.youtube.com/watch?v=abc', 'https://youtubei.googleapis.com/youtubei/v1/player']) {
        assert.deepEqual(await new Response(url, data).json(), media);
        assert.equal(await new Response(url, prefix + data).text(), prefix + JSON.stringify(media));
        const xhr = new XMLHttpRequest(url, data);
        xhr.readyState = 3;
        assert.equal(xhr.responseText, data);
        xhr.readyState = 4;
        assert.deepEqual(JSON.parse(xhr.responseText), media);
        assert.deepEqual(JSON.parse(xhr.response), media);
        assert.deepEqual(new XMLHttpRequest(url, adPlayer(), 'json').response, media);
        const bytes = new ArrayBuffer(8);
        assert.equal(new XMLHttpRequest(url, bytes, 'arraybuffer').response, bytes);
    }
    for (const url of ['https://example.org/player', 'https://www.youtube.com/api/stats/watchtime']) {
        assert.equal(await new Response(url, data).text(), data);
        assert.deepEqual(await new Response(url, data).json(), adPlayer());
        assert.equal(new XMLHttpRequest(url, data).responseText, data);
    }
    // A marker outside a feed or player envelope must leave the original
    // string untouched, including its whitespace and large integer spelling.
    const untouched = prefix + '{ "metadata": { "adSlots": [], "n": 9007199254740993 } }';
    assert.equal(await new Response(api + 'player', untouched).text(), untouched);
    assert.equal(new XMLHttpRequest(api + 'player', untouched).responseText, untouched);
    const wrapped = new XMLHttpRequest(api + 'player', JSON.stringify(nested));
    assert.deepEqual(JSON.parse(JSON.parse(wrapped.responseText).playerConfig.args.player_response), media);
    const malformed = '{"adSlots":';
    assert.equal(await new Response(api + 'player', malformed).text(), malformed);
    console.log('YouTube player, Shorts, feed, Fetch, XHR and passthrough checks passed');
}
check().catch(error => { console.error(error); process.exitCode = 1; });

// Codec selection is independent of the shield. Unsupported AVC must never
// take away the browser's existing playback options.
for (const avc of [false,true]) {
    const mse = {isTypeSupported: type => !type.includes('avc1') || avc};
    vm.runInNewContext(readFileSync(join(__dirname,'playback.js'),'utf8'), {window:{MediaSource:mse}});
    for (const codec of ['vp9','vp09.00.51.08','av01.0.04M.08'])
        assert.equal(mse.isTypeSupported('video/webm; codecs="'+codec+'"'), !avc);
    assert.equal(mse.isTypeSupported('audio/webm; codecs="opus"'), true);
    assert.equal(mse.isTypeSupported('video/mp4; codecs="avc1.42E01E"'), avc);
}

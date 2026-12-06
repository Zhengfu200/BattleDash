// Offline adaptation of the supplied, permission-cleared Grand Arena Showdown copy.
// Does not launch Geometry Dash or touch its saves. See maps/grand-arena/README.md.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { gzipSync, gunzipSync } from 'node:zlib';
import { bundledArenaSpawns } from '../server/arena-room.mjs';

export const sourceSha256 = '93a3ee316d6106ae8ee54775ff04b6631c37c4a1707d16c4193036a7db094831';
export const mapName = 'BD Grand Arena';
export const markerNames = [
    'BattleDash: Cyan Spawn', 'BattleDash: Orange Spawn',
];
export const markers = [[270, 225], [1200, 225]];
export const artIds = new Set([
    211, 503, 916, 917, 1004, 1132, 1292, 1741, 1887,
    2452, 3544, 3804, 3862, 4000, 4001, 4002, 4003, 4009,
]);
const maxBytes = 16 * 1024 * 1024;
const sha = bytes => createHash('sha256').update(bytes).digest('hex');
const mirror = x => 1470 - x;

export function parseRecord(record) {
    const tokens = record.split(',');
    while (tokens.length && tokens.at(-1) === '') tokens.pop();
    if (tokens.length % 2) tokens.push(''); // GD saves empty final header values.
    const result = {};
    for (let i = 0; i < tokens.length; i += 2) {
        if (!tokens[i]) continue;
        assert(!Object.hasOwn(result, tokens[i]), `Duplicate property ${tokens[i]}`);
        result[tokens[i]] = tokens[i + 1];
    }
    return result;
}
export const recordString = object => Object.entries(object).flat().join(',');
// GD's native decoder only flushes a partial Base64 quartet when it sees '='.
// Node's 'base64url' output omits this padding, truncating native gzip decoding.
export const pack = text => gzipSync(text, { level: 9 }).toString('base64').replaceAll('+', '-').replaceAll('/', '_');
export const unpack = text => gunzipSync(Buffer.from(text.trim(), 'base64url'), { maxOutputLength: maxBytes }).toString('utf8');

export function decodeLevel(bytes) {
    assert(bytes.length <= 4 * 1024 * 1024, 'Source exceeds 4 MiB');
    const xml = unpack(bytes.toString('utf8'));
    assert(xml.startsWith('<?xml') && xml.includes('<plist'), 'Not a native .gdlvl file');
    const source = xml.match(/<k>k4<\/k><s>(.*?)<\/s>/s)?.[1];
    assert(source, 'No k4 level data');
    const raw = unpack(source);
    const [header, ...records] = raw.split(';');
    return { xml, raw, source, header: parseRecord(header), objects: records.filter(Boolean).map(parseRecord) };
}

function cloneStatic(object) {
    const copy = { ...object };
    // Discard original group/trigger/editor-link state. Visual, scale and HSV fields remain.
    for (const key of ['57', '51', '71', '62', '87', '11', '36', '108', '155', '156', '103']) delete copy[key];
    copy[2] = String(Number(copy[2]) - 1170);
    copy[3] = String(Number(copy[3]) - 240);
    if (object[57]?.split('.').includes('12')) copy[3] = String(Number(copy[3]) - 60);
    return copy;
}

export function buildArena(bytes) {
    assert.equal(sha(bytes), sourceSha256, 'Unexpected source revision; review the crop before adapting a different copy');
    const input = decodeLevel(bytes);
    assert.equal(input.objects.length, 23482);
    assert(input.xml.includes('104957364'), 'Wrong source level');
    const inCrop = o => +o[2] >= 1200 && +o[2] <= 2610 && +o[3] >= 330 && +o[3] <= 1065;
    const visualLayer = input.objects.filter(o => o[20] === '8' && inCrop(o));
    assert.equal(visualLayer.length, 1928, 'Source art layer changed');
    // The original visual layer also contains real colorSpike hazards. Property 96 is
    // No Glow, not No Touch: remove these rather than trusting the source's layering.
    const removedVisualHazards = visualLayer.filter(o => o[1] === '216');
    assert.equal(removedVisualHazards.length, 24);
    const hazardPositions = new Set(removedVisualHazards.map(o => `${o[2]}:${o[3]}`));
    const removedSpikeArt = visualLayer.filter(o => ['2041', '3042'].includes(o[1]));
    assert.equal(removedSpikeArt.length, 48);
    for (const o of removedSpikeArt) assert(hazardPositions.has(`${o[2]}:${o[3]}`));
    // Remove the matching spike overlays too, so safe wall routes do not look hazardous.
    const sourceArt = visualLayer.filter(o => !['216', '2041', '3042'].includes(o[1]));
    for (const o of sourceArt) assert(artIds.has(+o[1]), `Unreviewed art ID ${o[1]}`);
    const sourceCollision = input.objects.filter(o => inCrop(o) && ['1', '83'].includes(o[1]) &&
        ['1', '11.16.1', '12.16.1'].includes(o[57]));
    assert.equal(sourceCollision.length, 110, 'Source collision layout changed');
    const sourceOrbs = input.objects.filter(o => o[1] === '36' && o[57] === '87');
    assert.equal(sourceOrbs.length, 4);

    // Property 121 is No Touch. Collision is provided only by the explicit solids below.
    const objects = sourceArt.map(o => ({ ...cloneStatic(o), 121: '1' }));
    const collisions = sourceCollision.map(o => ({ ...cloneStatic(o), 135: '1', 20: '0' }));
    objects.push(...collisions);
    const platforms = [];
    const existing = new Set(collisions.map(o => `${o[1]}:${o[2]}:${o[3]}`));
    const sourceArtTile = sourceArt.find(o => o[1] === '4002' && o[2] === '1905' && o[3] === '525');
    assert(sourceArtTile, 'Missing original platform artwork');
    const artTile = { ...cloneStatic(sourceArtTile), 121: '1' };

    // A tile is one 30-unit passable solid, with the original platform artwork above it.
    function platform(name, x, y, count) {
        const xs = Array.from({ length: count }, (_,i) => x + (i - (count - 1) / 2) * 30);
        for (const tileX of xs) {
            const key = `83:${tileX}:${y}`;
            if (existing.has(key)) continue;
            existing.add(key);
            const collision = { 1: '83', 2: String(tileX), 3: String(y), 20: '0', 134: '1', 135: '1', 64: '1', 67: '1' };
            objects.push(collision, { ...artTile, 2: String(tileX), 3: String(y) });
            collisions.push(collision);
        }
        platforms.push({ name, x, y, width: count * 30, surface: y + 15 });
    }
    const pair = (name, x, y, count) => {
        platform(`left-${name}`, x, y, count);
        platform(`right-${name}`, mirror(x), y, count);
    };
    for (const y of [195, 285, 375]) pair(`side-${y}`, 270, y, 4);
    platform('center-low', 735, 195, 5);
    platform('center-middle', 735, 285, 3);
    platform('center-top', 735, 375, 5);
    pair('approach-1', 390, 240, 3);
    pair('approach-2', 510, 285, 3);
    pair('approach-3', 630, 330, 3);
    // Alternative route through the lower central platform, and recovery from the floor.
    pair('lower-return', 630, 150, 3);
    pair('center-step', 630, 240, 3);
    pair('spawn-return', 180, 150, 3);
    // Half steps make the original 90-unit side-platform spacing usable by a normal Cube.
    pair('outer-step-1', 180, 240, 3);
    pair('outer-step-2', 180, 330, 3);
    pair('outer-link', 390, 375, 3);

    // Closed collision perimeter. Original floor/walls are retained; add a roof above play.
    for (let x = 105; x <= 1365; x += 30) {
        const o = { 1: '1', 2: String(x), 3: '825', 135: '1', 20: '0', 64: '1', 67: '1' };
        objects.push(o);
        collisions.push(o);
    }

    const orbs = sourceOrbs.map(o => ({ ...cloneStatic(o), 99: '1', 20: '1' }));
    objects.push(...orbs);
    for (let i = 0; i < markerNames.length; ++i) {
        objects.push({ 1: '914', 2: String(markers[i][0]), 3: String(markers[i][1]),
            31: Buffer.from(markerNames[i]).toString('base64'), 32: '0.35', 20: '2' });
    }
    const labels = [['CYAN',270,165],['ORANGE',1200,165],['BATTLEDASH',735,555],['THEASTRALITY - 104957364',735,525]];
    for (const [text, x, y] of labels) objects.push({ 1:'914', 2:String(x), 3:String(y),
        31:Buffer.from(text).toString('base64'), 32:'0.35', 20:'3', 21:'43', 24:'9' });

    // Preserve only the source's visual channels and known native physics fixes.
    const header = {};
    for (const k of ['kS38','kA6','kA7','kA17','kA18','kA25','kA31','kA32','kA33','kA34','kA37','kA38','kA39','kA40','kA41','kA45','kA48']) {
        if (Object.hasOwn(input.header, k)) header[k] = input.header[k];
    }
    Object.assign(header, { kA2:'0', kA3:'0', kA8:'0', kA10:'0', kA11:'0', kA20:'0',
        kA22:'1', kA29:'0', kA63:'0', kA13:'0', kA15:'1', kA16:'0' });
    const raw = [recordString(header), ...objects.map(recordString), ''].join(';');
    const source = pack(raw);
    const description = Buffer.from('BattleDash arena adapted from Grand Arena Showdown by TheAstrality (104957364). Static Cube routes; use BattleDash Maps for play.').toString('base64');
    // Same native single-level container as the supplied .gdlvl. k13 is editable,
    // k14 is verified; preserve editability without claiming completion/replay state.
    const xml = '<?xml version="1.0"?><plist version="1.0" gjver="2.0"><dict>' +
        '<k>kCEK</k><i>4</i><k>k23</k><i>5</i>' +
        `<k>k2</k><s>${mapName}</s><k>k3</k><s>${description}</s><k>k4</k><s>${source}</s>` +
        `<k>k5</k><s>TheAstrality / BattleDash</s><k>k13</k><t /><k>k14</k><f /><k>k21</k><i>2</i>` +
        `<k>k8</k><i>21</i><k>k16</k><i>1</i><k>k48</k><i>${objects.length}</i>` +
        '<k>k42</k><i>104957364</i><k>kI1</k><r>0</r><k>kI2</k><r>0</r><k>kI3</k><r>0.7</r><k>kI6</k><d /></dict></plist>';
    const gdlvl = pack(xml);
    const world = markers.map(([x,y]) => [x,y+90]);
    const transfer = { name: mapName, source: raw, audio: 21, song: 0, songs: '',
        spawns: world };
    return { input, header, objects, raw, source, gdlvl, transfer, platforms, collisions, orbs,
        removedVisualHazards: removedVisualHazards.length,
        removedSpikeArt: removedSpikeArt.length,
        retained: { art: sourceArt.length, collision: sourceCollision.length, orbs: sourceOrbs.length } };
}

export function validateArena(arena) {
    const checks = [];
    const check = (name, action) => { action(); checks.push({ name, result: 'pass' }); };
    check('native container and compressed level round trip', () => {
        const back = decodeLevel(Buffer.from(arena.gdlvl));
        assert.equal(back.raw, arena.raw);
        assert.equal(back.objects.length, arena.objects.length);
        assert.equal(back.xml.match(/<k>k2<\/k><s>(.*?)<\/s>/)[1], mapName);
        assert(back.xml.includes('<k>k13</k><t />'), 'Keep the arena editable');
        assert(back.xml.includes('<k>k14</k><f />'), 'Do not mark an unplayed arena verified');
    });
    check('native Base64URL padding for both container and level data', () => {
        for (const [label, encoded] of [['container', arena.gdlvl], ['level data', arena.source]]) {
            const bytes = Buffer.from(encoded, 'base64url');
            const canonical = bytes.toString('base64').replaceAll('+', '-').replaceAll('/', '_');
            assert.equal(encoded, canonical, `${label}: preserve native Base64URL padding`);
            assert.equal(encoded.length % 4, 0, `${label}: incomplete Base64 quartet`);
            gunzipSync(bytes, { maxOutputLength: maxBytes });
        }
    });
    check('Platformer, normal Cube, single player, default gravity', () => {
        assert.equal(arena.header.kA22, '1');
        assert.equal(arena.header.kA2, '0');
        for (const k of ['kA3','kA8','kA10','kA11','kA20','kA29','kA63']) assert.equal(arena.header[k], '0');
    });
    check('exactly two BattleDash spawn markers and one Y +90 conversion', () => {
        const all = arena.objects.filter(o => o[1] === '914').map(o => ({ o, text:Buffer.from(o[31], 'base64').toString() }));
        for (let i=0;i<markerNames.length;i++) {
            const found = all.filter(x => x.text === markerNames[i]);
            assert.equal(found.length, 1);
            assert.deepEqual([+found[0].o[2],+found[0].o[3]], markers[i]);
        }
        assert.equal(all.filter(entry => entry.text.startsWith('BattleDash: ')).length, 2);
        assert.notDeepEqual(markers[0], markers[1]);
        assert.deepEqual(arena.transfer.spawns, [[270,315],[1200,315]]);
    });
    check('size and coordinate limits', () => {
        assert(Buffer.byteLength(arena.source) <= 4*1024*1024);
        assert(Buffer.byteLength(arena.raw) <= maxBytes);
        assert(Buffer.byteLength(JSON.stringify(arena.transfer)) <= maxBytes+8192);
        for (const o of arena.objects) {
            assert(Number.isInteger(+o[1]) && +o[1]>0);
            assert(Number.isFinite(+o[2]) && +o[2]>=0 && +o[2]<=1470);
            assert(Number.isFinite(+o[3]) && +o[3]>=0 && +o[3]<=825);
        }
    });
    check('reviewed object IDs; no triggers, original groups, mode portals or endpoints', () => {
        const keep = new Set([...artIds,1,83,36,914]);
        for (const o of arena.objects) {
            assert(keep.has(+o[1]), `Unreviewed object ${o[1]}`);
            for (const k of ['57','51','71','62','87','108','155','156']) assert(!Object.hasOwn(o,k), `Remaining link ${k}`);
        }
    });
    check('original visual-layer spikes removed; artwork has explicit No Touch', () => {
        assert.equal(arena.removedVisualHazards, 24);
        assert.equal(arena.removedSpikeArt, 48);
        assert(!arena.objects.some(o => ['216', '2041', '3042'].includes(o[1])));
        for (const o of arena.objects.filter(o => artIds.has(+o[1]))) assert.equal(o[121], '1');
        for (const o of arena.collisions) {
            assert.notEqual(o[121], '1');
            if (o[1] === '83') assert.equal(o[134], '1');
        }
    });
    check('spawn clearance and symmetric collision layout', () => {
        const tiles = arena.collisions;
        const keys = new Set(tiles.map(o=>`${o[1]}:${o[2]}:${o[3]}`));
        for (const o of tiles) assert(keys.has(`${o[1]}:${mirror(+o[2])}:${o[3]}`), `Unmirrored tile ${recordString(o)}`);
        for (const [x,y] of markers) {
            assert(tiles.some(o=>Math.abs(+o[2]-x)<=15 && +o[3]+30===y), 'Spawn has no support');
            for (const o of tiles) assert(!(Math.abs(+o[2]-x)<30 && Math.abs(+o[3]-y)<30), 'Spawn intersects a solid');
        }
    });
    check('connected mirrored route with 45-unit rises and bounded gaps', () => {
        for (const side of ['left','right']) {
            const names = [`${side}-side-195`,`${side}-approach-1`,`${side}-approach-2`,`${side}-approach-3`,'center-top'];
            const route=names.map(name=>arena.platforms.find(p=>p.name===name));
            for(let i=1;i<route.length;i++) {
                assert.equal(route[i].y-route[i-1].y,45);
                const gap=Math.abs(route[i].x-route[i-1].x)-(route[i].width+route[i-1].width)/2;
                assert(gap<=30, `Route gap ${gap} exceeds the design limit`);
            }
        }
        // Geometry check only: engine jump impulses, travel time and visual collision need playtesting.
    });
    check('closed floor, side walls and ceiling', () => {
        const walls=new Set(arena.collisions.filter(o=>o[1]==='1').map(o=>`${o[2]}:${o[3]}`));
        for(let x=105;x<=1365;x+=30) { assert(walls.has(`${x}:105`)); assert(walls.has(`${x}:825`)); }
        for(let y=105;y<=825;y+=30) { assert(walls.has(`105:${y}`)); assert(walls.has(`1365:${y}`)); }
    });
    check('original yellow orbs are mirrored and repeatable', () => {
        assert.equal(arena.orbs.length,4);
        for(const o of arena.orbs) {
            assert.equal(o[99],'1');
            assert(arena.orbs.some(p=>+p[2]===mirror(+o[2])&&p[3]===o[3]));
        }
    });
    check('bundled arena contains the expected source and the relay uses the same spawns', () => {
        assert.equal(arena.transfer.source, arena.raw);
        assert.deepEqual(arena.transfer.spawns, bundledArenaSpawns[1]);
    });
    return checks;
}

export function layoutSvg(arena) {
    const scale=.85, ox=40, oy=790;
    const x=v=>ox+v*scale, y=v=>oy-v*scale;
    const rect=(left,bottom,w,h,fill,stroke='none')=>`<rect x="${x(left)}" y="${y(bottom+h)}" width="${w*scale}" height="${h*scale}" fill="${fill}" stroke="${stroke}"/>`;
    let svg='<svg xmlns="http://www.w3.org/2000/svg" width="1330" height="900" viewBox="0 0 1330 900"><rect width="1330" height="900" fill="#111a24"/>';
    svg+='<g font-family="Arial,sans-serif" fill="#e6eaf0"><text x="40" y="36" font-size="25">BD GRAND ARENA · collision layout</text><text x="40" y="62" font-size="15">Editor coordinates · schematic, not a game screenshot · source: TheAstrality / 104957364</text></g>';
    for(const o of arena.collisions) svg+=rect(+o[2]-15,+o[3]-15,30,30,o[1]==='1'?'#425267':'#b99a62');
    for(const side of [0,1]) {
        const route=[[270,225],[390,270],[510,315],[630,360],[735,405]].map(([px,py])=>[side?mirror(px):px,py]);
        svg+=`<polyline points="${route.map(([px,py])=>`${x(px)},${y(py)}`).join(' ')}" fill="none" stroke="${side?'#ff9b42':'#38d9ed'}" stroke-width="3" stroke-dasharray="7 6"/>`;
    }
    for(const o of arena.orbs) svg+=`<circle cx="${x(+o[2])}" cy="${y(+o[3])}" r="10" fill="#ffe176" stroke="#fff0bc" stroke-width="2"/>`;
    for(let i=0;i<2;i++) {
        const [px,py]=markers[i]; svg+=rect(px-15,py-15,30,30,i?'#ff9b42':'#38d9ed');
        svg+=`<text x="${x(px)}" y="${y(py)-24}" fill="#fff" font-family="Arial" font-size="16" text-anchor="middle">${i?'Orange':'Cyan'} (${px}, ${py})</text>`;
    }
    svg+='<g font-family="Arial" font-size="16" fill="#bec9d4"><text x="40" y="845">Solid perimeter + passable platforms · four repeatable yellow orbs · mirrored 45-unit approach steps</text><text x="40" y="872">In BattleDash world space add 90 to Y once. Route timing, actual collision and multiplayer remain to be playtested.</text></g></svg>';
    return svg;
}

function main() {
    const root=resolve(dirname(fileURLToPath(import.meta.url)),'..');
    const input=resolve(process.argv[2]??resolve(root,'Grand Arena Showdown.gdlvl'));
    const out=resolve(process.argv[3]??resolve(root,'maps/grand-arena'));
    const bytes=readFileSync(input), arena=buildArena(bytes), checks=validateArena(arena);
    const files={
        'BD-Grand-Arena-v1.gdlvl':arena.gdlvl,
        'BD-Grand-Arena-v1.level.txt':arena.raw,
        'BD-Grand-Arena-v1.transfer.json':JSON.stringify(arena.transfer),
        'layout.svg':layoutSvg(arena),
    };
    const report={
        date:'2026-12-06',name:mapName,revision:2,encodingRevision:2,
        source:{file:'Grand Arena Showdown.gdlvl',levelId:104957364,author:'TheAstrality',sha256:sha(bytes),bytes:bytes.length,objects:arena.input.objects.length},
        crop:{editorBounds:[1200,330,2610,1065],selection:'original editor layer 8 artwork excluding 24 ID 216 hazards and their 48 ID 2041/3042 overlays; group 1/11.16.1/12.16.1 solids; group 87 yellow orbs',translation:[-1170,-240],rightSidePlatformAdjustment:[0,-60],removedVisualHazards:arena.removedVisualHazards,removedSpikeArt:arena.removedSpikeArt,artNoTouchProperty:121},
        retained:arena.retained,removedOriginalObjects:arena.input.objects.length-Object.values(arena.retained).reduce((a,b)=>a+b,0),
        output:{objects:arena.objects.length,expandedBytes:Buffer.byteLength(arena.raw),compressedBytes:Buffer.byteLength(arena.source),transferBytes:Buffer.byteLength(files['BD-Grand-Arena-v1.transfer.json']),
            objectIds:[...new Set(arena.objects.map(o=>+o[1]))].sort((a,b)=>a-b)},
        markers:markerNames.map((name,i)=>({name,editor:markers[i],world:[markers[i][0],markers[i][1]+90]})),
        platforms:arena.platforms,checks,
        limitations:[
            'Offline allowlist is a review of this source copy, not execution of Geometry Dash GameObject::createWithKey or supportForObject.',
            'Geometry checks assume 30-unit ID 1/83 collision tiles. Engine collision, visuals and passable behavior await user playtesting.',
            'This generator does not perform game import, preview, route timing, LAN transfer, respawn or full-round verification; see README and PROJECT-LOG for separate in-game evidence.',
        ],
        artifacts:Object.fromEntries(Object.entries(files).map(([name,contents])=>[name,{bytes:Buffer.byteLength(contents),sha256:sha(contents)}])),
    };
    mkdirSync(out,{recursive:true});
    for(const [name,contents] of Object.entries(files)) writeFileSync(resolve(out,name),contents);
    writeFileSync(resolve(out,'validation.json'),JSON.stringify(report,null,2)+'\n');
    assert.equal(sha(readFileSync(input)),sourceSha256,'Input was modified');
    console.log(JSON.stringify({out,objects:arena.objects.length,checks:checks.length,sha256:sha(arena.gdlvl),bytes:Buffer.byteLength(arena.gdlvl)},null,2));
}
if(process.argv[1]&&import.meta.url===pathToFileURL(resolve(process.argv[1])).href) main();

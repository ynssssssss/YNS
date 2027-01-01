// Render the checked-in benchmark samples without external chart dependencies.
const fs = require('node:fs')
const path = require('node:path')
const large = require('./large-check.json').medianMs
const small = require('./comparison.json').results.find(r => r.name === 'edit-1002').medianMs
const tokens = require('./tokens.json').filter(r => r.encoding === 'o200k_base')
const mint = '#66f4be', white = '#f3f8ff', muted = '#b5c6da'
function chart(file, title, caption, panels) {
    let y = 105
    const body = []
    function label(x, pos, value, size, color = white, weight = 400, anchor = 'start') {
        body.push(`<text x="${x}" y="${pos}" fill="${color}" font-size="${size}" font-weight="${weight}" text-anchor="${anchor}">${value}</text>`)
    }
    label(40, 53, title, 32, white, 700)
    label(40, 87, caption, 20, muted)
    for (const [heading, note, rows, unit] of panels) {
        y += 41
        label(40, y, heading, 24, white, 700)
        label(1080, y, note, 20, muted, 400, 'end')
        const max = Math.max(...rows.map(row => row[1]))
        for (const [name, value, highlight] of rows) {
            y += 48
            const color = highlight ? mint : '#92aacc'
            const width = (640 * value / max).toFixed(2)
            label(40, y, name, 21, highlight ? mint : white)
            body.push(`<rect x="272" y="${y-20}" width="640" height="24" rx="5" fill="#223249"/>`)
            body.push(`<rect x="272" y="${y-20}" width="${width}" height="24" rx="5" fill="${color}"/>`)
            label(1080, y, value.toLocaleString('en-US', {maximumFractionDigits:2}) + unit, 22, highlight ? mint : white, 700, 'end')
        }
        y += 23
    }
    const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="1120" height="${y+16}" viewBox="0 0 1120 ${y+16}" role="img">
<title>${title}</title>
<rect width="1120" height="${y+16}" rx="20" fill="#0c1422"/>
<g font-family="Arial, sans-serif">
${body.join('\n')}
</g>
</svg>\n`
    fs.writeFileSync(path.join(__dirname, '..', 'docs', file+'.svg'), svg)
}
chart('feedback','How long until the check returns?', 'Fresh processes on Windows x64   /   Median time   /   Each group has its own scale', [
    ['25,000 generated functions', '7 runs per tool', [
        ['YNS 3.1 agent',large.yns,true], ['Blood 0.0.28',large.blood]
    ], ' ms'],
    ['1,002 functions · earlier benchmark', '12 runs per tool', [
        ['YNS 2.0 agent',small.yns,true], ['JavaScript · Node.js',small.node], ['C++ · MSVC',small.cpp]
    ], ' ms']
])
chart('messages','How much context does one edit session use?', 'Seven requests and replies   /   o200k_base tokens   /   Each group has its own scale',
    tokens.map(t => [t.extra ? 'With 1,000 extra functions' : 'Small example', t.savedPercent+'% fewer tokens', [
        ['YNS compact patches',t.optimized.total,true], ['YNS full source',t.baseline.total]
    ], '']))

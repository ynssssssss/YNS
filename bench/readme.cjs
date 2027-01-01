// Rebuild the README figures from the published measurements with Node.js.
const fs = require('node:fs')
const path = require('node:path')
const check = require('./large-check.json').medianMs
const records = require('./comparison-31.json').results
const times = name => records.find(r => r.name === name).medianMs
const ink = '#1a2529', red = '#ae3425', paper = '#fcf9ee'
const serif = 'Georgia, Times New Roman, serif'
const mono = 'Courier New, monospace'
const names = {yns:'YNS 3.1', blood:'Blood', node:'JavaScript', cpp:'C++', csharp:'C#'}
const label = (x,y,s,size,font=mono,color=ink,weight=400,anchor='start') =>
    `<text x="${x}" y="${y}" text-anchor="${anchor}" font-family="${font}" font-weight="${weight}" fill="${color}" font-size="${size}">${s}</text>`
const rule = (x,y,w,color=ink,h=1) => `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${color}"/>`

function panel({heading,values,keys},i) {
    const x = i%2 ? 560 : 32, y = 127 + Math.floor(i/2)*284
    const max = Math.max(...keys.map(k => values[k]))
    const interval = [5,10,15,20,25,30,40,50,75,100,125,150,200,250,500,1000,1250,1500].find(n=>4*n>=max)
    if(!interval || !keys.every(k => values[k]>0)) throw Error(heading)
    const plot = x+143
    const height = 46*keys.length
    const parts = [label(x,y,heading,26,serif,ink,700)]
    for(let t=0;t<=4;t++){
        const tx=plot+67*t
        parts.push(rule(tx,y+18,1,t ? '#c0bfb3' : ink,height+5),
            label(tx,y+43+height,t*interval,17,mono,ink,400,'middle'))
    }
    parts.push(rule(plot,y+18+height,269))
    keys.forEach((k,j)=>{
        const cy = y+41+j*46
        const width = (268*values[k]/(4*interval)).toFixed(2)
        const color = k==='yns'?red:ink
        parts.push(label(x,cy+7,names[k],21,mono,color,700),
            `<rect x="${plot}" y="${cy-12}" width="${width}" height="24" fill="${k==='yns'?red:'url(#hatch)'}" stroke="${color}"/>`,
            label(x+503,cy+7,values[k].toFixed(1),21,mono,color,700,'end'))
    })
    return parts.join('\n')
}

function figure(file,no,title,panels,foot,height){
    const content = [
        `<svg xmlns="http://www.w3.org/2000/svg" width="1096" height="${height}" viewBox="0 0 1096 ${height}" role="img">`,
        `<title>${title} — median milliseconds, lower is better</title>`,
        '<defs><pattern id="hatch" width="6" height="6" patternUnits="userSpaceOnUse"><rect width="6" height="6" fill="#e1e2d9"/><path d="M-1 1L1 -1M0 6L6 0M5 7L7 5" stroke="#26383e" stroke-width="1.8"/></pattern></defs>',
        rule(0,0,1096,paper,height),rule(32,20,1032,ink,3),
        label(32,66,'FIG. '+no,22,mono,red,700),
        label(149,66,title,36,serif,ink,700),
        label(1064,64,'MEDIAN MS  /  LOWER IS BETTER',19,mono,ink,700,'end'),
        rule(32,83,1032),...panels.map(panel),
        rule(32,height-49,1032),label(32,height-18,foot,18),'</svg>'
    ]
    fs.writeFileSync(path.join(__dirname,'..','docs',file+'.svg'),content.join('\n')+'\n')
}
figure('feedback','01','Checking a source edit',[
    {heading:'1,002 functions',values:times('edit-1002'),keys:['yns','node','cpp']},
    {heading:'25,000 functions',values:check,keys:['yns','blood']}
],'Windows x64  /  Fresh processes  /  12 runs at left, 7 at right  /  Separate scales',371)
figure('runtime','02','Running a program',[
    ['vectors','Vectors · 8 million values'],['recursion','Recursion · Fibonacci(36)'],
    ['primes','Prime count · 1 million'],['text','Text · 500,000 lines']
].map(([name,heading])=>({heading,values:times(name),keys:['yns','cpp','csharp','node']})),
'Windows x64  /  12 runs each  /  Startup and I/O included  /  Separate scales',705)

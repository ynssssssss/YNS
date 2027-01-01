// Optional benchmark dependency only. Run from the repository root.
const fs = require('node:fs')
const assert = require('node:assert/strict')
const {spawnSync} = require('node:child_process')
const {getEncoding} = require('../build/token-tools/node_modules/js-tiktoken')
const encodings = ['o200k_base','cl100k_base'].map(name => [name,getEncoding(name)])
const file = 'examples/live.yns'
const original = fs.readFileSync(file,'utf8').replaceAll('\r','').trimEnd()+'\n'
const line = obj => JSON.stringify(obj)+'\n'
const report = []
for (const extra of [0,1000]) {
    const source = original+Array.from({length:extra},(_,i)=>'fn extra'+i+'(n:u64)->u64{n+'+i+'}\n').join('')
    const run = (compact,apply=false) => {
        const mode = compact ? {compact:true} : {}
        const change = (op,to) => ({op,revision:1,...mode,...(compact ?
            {patch:{from:'n + 1',to}} : {file,source:source.replace('n + 1',to)})})
        const requests = [
            {op:'test',file,source,...mode},
            {op:'context',name:'delta',...mode},
            change('preview','n + 0'),
            ...(apply ? [change('apply','n + 3')] : [
                change('preview','n + 3'),
                change('reload','n + 3'),
                {op:'test',changed:true,...mode}
            ]),
            {op:'tick',...mode}
        ]
        const proc = spawnSync('build/ynsc/agent.exe',['serve'],{
            input:requests.map(line).join(''),encoding:'utf8',timeout:30000,maxBuffer:8000000})
        assert.equal(proc.status,0,proc.stderr)
        const replies = proc.stdout.trim().split('\n').map(s=>JSON.parse(s))
        assert.deepEqual(replies.map(r=>r.ok),apply?[true,true,false,true,true]:[true,true,false,true,true,true,true])
        assert.deepEqual(replies.map(r=>r.revision),apply?[1,1,1,2,2]:[1,1,1,1,2,2,2])
        assert.equal(replies[0].passed,2)
        assert.equal(replies[1].symbol.callers[0],'step')
        assert.equal(replies[2].results[0].seed,0)
        assert.equal(replies[3].passed,1)
        if(apply)assert.equal(replies[3].applied,true)
        assert.equal(replies[apply?3:4].reused,5+extra)
        assert.equal(replies[apply?3:5].skipped,1)
        assert.equal(replies.at(-1).state,3)
        for (const r of replies) {
            if ('elapsed_us' in r) r.elapsed_us = 0
            if (r.symbol) r.symbol.file=file
            for(const item of r.results || []) if(item.diagnostic) item.diagnostic.file=file
        }
        return {requests,replies}
    }
    const full=run(false), compact=run(true), applied=run(true,true)
    for (const [encoding,codec] of encodings) {
        const count = items => items.reduce((sum,obj)=>sum+codec.encode(line(obj)).length,0)
        const totals = ({requests,replies}) => {
            const sent=count(requests), received=count(replies)
            return {sent,received,total:sent+received}
        }
        const baseline=totals(full), optimized=totals(compact)
        report.push({extra,encoding,baseline,optimized,applied:totals(applied),savedPercent:+(100*(1-optimized.total/baseline.total)).toFixed(1)})
    }
}
console.log(JSON.stringify(report,null,2))

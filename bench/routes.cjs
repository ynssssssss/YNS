// Edit the routing module used by examples/gateway.yns and run all three
// affected tests. Both programs share the exact function and test bodies.
const fs=require('node:fs'), path=require('node:path')
const {execFileSync}=require('node:child_process')
const root=path.resolve(__dirname,'..')
const cwd=fs.mkdtempSync(path.join(root,'build','routes-'))
const source=fs.readFileSync(path.join(root,'examples','routes.yns'),'utf8')
const agent=path.join(root,'build','ynsc','agent.exe')
const blood=path.resolve(process.argv[2])
const write=(name,text)=>fs.writeFileSync(path.join(cwd,name),text)
const run=(cmd,...args)=>execFileSync(cmd,args,{cwd,encoding:'utf8',windowsHide:true,timeout:120000})
const version=run(blood,'--version').trim()
write('package.blood','Package { name: "bench", version: "1.0.0", entry: "bench.main" }')
const samples={yns:[],blood:[]}
for(let i=0;i<8;i++){
    const shared=source.replaceAll('/health','/health'+i)
    write('main.yns',shared+'\nfn main() {}\n')
    write('main.blood','namespace bench\n'+shared+'\npub fn main() {}\n')
    for(const tool of i%2?['blood','yns']:['yns','blood']){
        const start=performance.now()
        const reply=tool==='yns'?run(agent,'test','main.yns','--changed','--json'):run(blood,'test','--offline')
        const ms=+(performance.now()-start).toFixed(3)
        if(tool==='yns'?JSON.parse(reply).passed!==3:!reply.includes('executed=3 passed=3'))throw Error(reply)
        if(i)samples[tool].push(ms)
        console.log(i,tool,ms)
    }
}
const medianMs=Object.fromEntries(Object.entries(samples).map(([k,v])=>[k,[...v].sort((a,b)=>a-b)[3]]))
const report={version,os:require('node:os').release(),cpu:process.env.PROCESSOR_IDENTIFIER,tests:3,medianMs,samples}
fs.writeFileSync(path.join(root,'build','routes.json'),JSON.stringify(report,null,2)+'\n')
console.log(medianMs)

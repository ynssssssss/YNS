// Compare the public check commands on the same generated function bodies.
const fs=require('node:fs'), path=require('node:path')
const {execFileSync}=require('node:child_process')
const root=path.resolve(__dirname,'..')
const cwd=fs.mkdtempSync(path.join(root,'build','large-check-'))
const agent=path.join(root,'build','ynsc','agent.exe')
const blood=path.resolve(process.argv[2])
const write=(name,text)=>fs.writeFileSync(path.join(cwd,name),text)
const run=(cmd,...args)=>execFileSync(cmd,args,{cwd,encoding:'utf8',windowsHide:true,timeout:180000})
const version=run(blood,'--version').trim()
write('package.blood','Package { name: "bench", version: "1.0.0", entry: "bench.main" }')
const functions=25000
const extra=Array.from({length:functions},(_,i)=>
    'pub fn calc'+i+'(x: u64) -> u64 {\n    let total = '+(i%50?'calc'+(i-1)+'(x)':'x')+'\n    total + 1\n}\n').join('')
const samples={yns:[],blood:[]}
for(let i=0;i<8;i++){
    const text=extra.replace('total + 1','total + '+(i+1))
    write('main.yns',text+'fn main() { print(calc49(1)) }\n')
    write('main.blood','namespace bench\n'+text+
        'pub fn main() needs { std.sys.Stdio } fails { std.sys.IoError } {\n'+
        '    let answer = calc49(1)\n    std.sys.Stdio.write_out("$answer\\n")?\n}\n')
    for(const tool of i%2?['blood','yns']:['yns','blood']){
        const start=performance.now()
        const reply=tool==='yns'?run(agent,'check','main.yns','--json'):run(blood,'check','--offline')
        const ms=+(performance.now()-start).toFixed(3)
        if(tool==='yns'&&JSON.parse(reply).checked.length!==functions+1)throw Error('Incomplete check')
        if(i)samples[tool].push(ms)
        console.log(i,tool,ms)
    }
}
const medianMs=Object.fromEntries(Object.entries(samples).map(([k,v])=>[k,[...v].sort((a,b)=>a-b)[3]]))
const report={version,os:require('node:os').release(),cpu:process.env.PROCESSOR_IDENTIFIER,functions,medianMs,samples}
fs.writeFileSync(path.join(root,'build','large-check.json'),JSON.stringify(report,null,2)+'\n')
console.log(medianMs)

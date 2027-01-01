// Optional comparison. Pass a trusted Blood executable as the first argument.
const fs = require('node:fs')
const path = require('node:path')
const {execFileSync} = require('node:child_process')
const root = path.resolve(__dirname,'..')
const cwd = fs.mkdtempSync(path.join(root,'build','budget-'))
const blood = path.resolve(process.argv[2])
const agent = path.join(root,'build','ynsc','agent.exe')
const source = fs.readFileSync(path.join(root,'examples','budget.yns'),'utf8')
const logic = source.slice(0,source.indexOf('fn main'))
const bloodApp = 'namespace bench\n'+logic+String.raw`pub fn main() needs { std.sys.Stdio } fails { std.sys.IoError, std.Malformed } {
    let line = std.sys.Stdio.read_all_bytes(128)?.to_str()?
    let spent = std.num.parse_u64(line.trim()) ?? 0
    let total = available(spent)
    std.sys.Stdio.write_out("$total\n")?
}
`
const run = (exe,args)=>execFileSync(exe,args,{cwd,encoding:'utf8',timeout:60000,windowsHide:true})
const samples={yns:[],blood:[]}
fs.writeFileSync(path.join(cwd,'package.blood'),'Package { name: "bench", version: "1.0.0", entry: "bench.main" }')
const version=run(blood,['--version']).trim()
for(let i=0;i<14;i++){
    fs.writeFileSync(path.join(cwd,'main.yns'),source.replace('10000',String(10000+i)))
    fs.writeFileSync(path.join(cwd,'main.blood'),bloodApp.replace('10000',String(10000+i)))
    for(const tool of i%2?['yns','blood']:['blood','yns']){
        const start=performance.now()
        const output=tool==='yns'?run(agent,['check','main.yns','--json']):run(blood,['check','--offline'])
        const ms=performance.now()-start
        if(tool==='yns'&&!JSON.parse(output).ok)throw Error(output)
        if(i>=3)samples[tool].push(+ms.toFixed(3))
    }
}
const medianMs=Object.fromEntries(Object.entries(samples).map(([k,v])=>[k,[...v].sort((a,b)=>a-b)[5]]))
const report={version,os:require('node:os').release(),cpu:process.env.PROCESSOR_IDENTIFIER,medianMs,samples}
fs.writeFileSync(path.join(root,'build','budget-results.json'),JSON.stringify(report,null,2)+'\n')
console.log(report)

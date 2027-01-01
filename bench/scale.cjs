// Generate a multi-file scalar project with cross-file calls and observable edits.
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict')
const {spawn}=require('node:child_process')
const {createInterface}=require('node:readline')
const root=path.resolve(__dirname,'..')
const baseline=process.argv[2]
const agent=baseline?path.resolve(baseline):path.join(root,'build','ynsc','agent.exe')
const cwd=fs.mkdtempSync(path.join(root,'build','scale-'))
const files=100,perFile=250,rounds=7
const write=(name,text)=>fs.writeFileSync(path.join(cwd,name),text)
function unit(file,edit){
    let text=''
    for(let j=0;j<perFile;j++){
        const n=file*perFile+j
        const arg=j?'calc'+(n-1)+'(x)':'x'
        text+='pub fn calc'+n+'(x: u64) -> u64 {\n    let total = '+arg+'\n    total + '+(n===0?edit:1)+'\n}\n'
    }
    return text
}
let entry=''
for(let i=0;i<files;i++){
    write('part'+i+'.yns',unit(i,1))
    entry+='use "part'+i+'.yns"\n'
}
// Keep the executed chain below the interpreter depth bound.
entry+='fn main() { print(calc49(1)) }\n'
for(let i=0;i<files;i++) entry+='test "part'+i+'" { assert calc'+(i*perFile+49)+'(1) >= 51 }\n'
write('main.yns',entry)
async function measure(){
    const child=spawn(agent,['serve'],{cwd,windowsHide:true,stdio:['pipe','pipe','inherit']})
    const lines=createInterface({input:child.stdout})[Symbol.asyncIterator]()
    const samples={search:[],test:[]}
    const cold={}
    const ask=async request=>{
        const start=performance.now()
        child.stdin.write(JSON.stringify({...request,compact:true})+'\n')
        const {value}=await lines.next()
        const ms=+(performance.now()-start).toFixed(3)
        const reply=JSON.parse(value)
        assert.equal(reply.ok,true,JSON.stringify(reply.diagnostic))
        return {reply,ms}
    }
    try{
        for(let i=0;i<=rounds;i++){
            if(i)write('part0.yns',unit(0,1+i))
            for(const op of baseline?['test']:i%2?['search','test']:['test','search']){
                const {reply:r,ms}=await ask({op,file:'main.yns',query:'calc49',max_bytes:512,changed:true})
                if(op==='search'){
                    assert.equal(r.indexed,i?1:101)
                    assert.ok(r.items[0].signature.startsWith('pub fn calc49 ')||r.items[0].signature.startsWith('fn calc49 '))
                    assert.ok(r.bytes<=512)
                }else{
                    assert.equal(r.checked_count,i?1:25101)
                    assert.equal(r.passed,i?1:100)
                    assert.equal(r.skipped,i?99:0)
                    if(i)assert.equal(r.reused,25100)
                }
                if(i)samples[op].push(ms)
                else cold[op]=ms
            }
            assert.equal((await ask({op:'run'})).reply.stdout,(51+i)+'\n')
        }
    }finally{child.stdin.end()}
    const medianMs=Object.fromEntries(Object.entries(samples).filter(([,v])=>v.length).map(([k,v])=>[k,[...v].sort((a,b)=>a-b)[3]]))
    const report={files:files+1,lines:files*perFile*4+entry.trim().split('\n').length,functions:files*perFile+1,tests:files,rounds,cold,medianMs,samples}
    fs.writeFileSync(path.join(root,'build',baseline?'scale-30.json':'scale.json'),JSON.stringify(report,null,2)+'\n')
    console.log(report)
}
measure().catch(e=>{console.error(e);process.exitCode=1})

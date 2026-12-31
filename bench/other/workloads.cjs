const input=require('node:fs').readFileSync(0)
const kind=process.argv[2]
function fib(n){return n<2?n:fib(n-1)+fib(n-2)}
function prime(n){
    for(let d=2;d*d<=n;d++)if(n%d===0)return false
    return true
}
let total=0
if(kind==='text'){
    for(let i=0;i<input.length;i++)if(input[i]===44)total++
}else{
    const n=Number(input.toString().trim())
    if(kind==='recursion')total=fib(n)
    else if(kind==='primes'){
        for(let i=2;i<n;i++)if(prime(i))total++
    }else if(kind==='vectors'){
        const values=new Float64Array(n)
        for(let i=0;i<n;i++)values[i]=i%256
        for(let i=0;i<n;i++)total+=values[i]
    }else throw Error(kind)
}
console.log(total)

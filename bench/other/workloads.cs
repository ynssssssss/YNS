using System;
using System.Collections.Generic;
class Bench {
    static ulong Fib(ulong n){return n<2?n:Fib(n-1)+Fib(n-2);}
    static bool Prime(ulong n){
        for(ulong d=2;d*d<=n;++d)if(n%d==0)return false;
        return true;
    }
    static void Main(string[] args){
        ulong total=0;
        if(args[0]=="text"){
            var input=Console.OpenStandardInput();
            var text=new byte[16777216];int len=0,count;
            while((count=input.Read(text,len,text.Length-len))>0)len+=count;
            for(int i=0;i<len;i++)if(text[i]==44)total++;
        }else{
            ulong n=ulong.Parse(Console.ReadLine());
            if(args[0]=="recursion")total=Fib(n);
            else if(args[0]=="primes"){
                for(ulong i=2;i<n;++i)if(Prime(i))total++;
            }else if(args[0]=="vectors"){
                var values=new List<ulong>((int)n);
                for(ulong i=0;i<n;++i)values.Add(i%256);
                foreach(var x in values)total+=x;
            }else throw new ArgumentException();
        }
        Console.WriteLine(total);
    }
}

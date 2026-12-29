import http from 'node:http';
import {readWorkbenchFile} from './preview.mjs';
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawn} from 'node:child_process';
import {validate,limits} from './public/model.mjs';
import {playerRootForBalanceDir,resetPlayerProfile,syncPlayerEquipment} from '../PlayerWorkbench/lib/studio-sync.mjs';
import {readPlayerSizes,savePlayerSizes} from '../PlayerWorkbench/lib/sizes-editor.mjs';

const here=path.dirname(fileURLToPath(import.meta.url));
const read=file=>JSON.parse(fs.readFileSync(file,'utf8').replace(/^\uFEFF/,''));
const defaults=validate(read(path.join(here,'default.json')));
const publicFiles={'/m249.svg':'m249.svg','/awm.svg':'awm.svg','/':'index.html','/style.css':'style.css','/app.mjs':'app.mjs','/model.mjs':'model.mjs','/rifle.svg':'rifle.svg','/heavy.svg':'heavy.svg','/sks.svg':'sks.svg','/sks-advanced.svg':'sks-advanced.svg','/kit.mjs':'kit.mjs','/curves.mjs':'curves.mjs'};
const types={'.html':'text/html','.css':'text/css','.mjs':'text/javascript','.svg':'image/svg+xml'};

export function service(dir){
    const file=path.join(dir,'active.json');
    const history=path.join(dir,'history');
    const playerRoot=playerRootForBalanceDir(dir);
    const list=()=>fs.existsSync(history)?fs.readdirSync(history).filter(k=>/^\d+\.json$/.test(k)).sort().reverse():[];
    const revision=()=>fs.existsSync(file)?String(fs.statSync(file,{bigint:true}).mtimeNs):'0';
    const current=()=>fs.existsSync(file)?validate(read(file)):defaults;
    return http.createServer(async(req,res)=>{
        const host='127.0.0.1:'+req.socket.localPort;
        const send=(code,obj,type='application/json')=>{
            res.writeHead(code,{'Content-Type':type+'; charset=utf-8','Cache-Control':'no-store',
              'X-Content-Type-Options':'nosniff','Content-Security-Policy':"default-src 'self'; style-src 'self' 'unsafe-inline'; frame-ancestors 'none'"});
            res.end(typeof obj==='string'?obj:JSON.stringify(obj));
        };
        try{
            if(req.headers.host!==host)return send(403,{error:'请使用本机地址'});
            if(req.method==='GET'){
                if(Object.hasOwn(publicFiles,req.url)){
                    const name=publicFiles[req.url];
                    return send(200,readWorkbenchFile(path.join(here,'public'),name),types[path.extname(name)]);
                }
                if(req.url==='/api/data'){
                    let data=defaults,warning='';
                    try{data=current()}catch{warning='本地配置损坏，已载入默认草稿。保存时会备份原文件。'}
                    return send(200,{data,warning,revision:revision(),history:list()});
                }
                if(req.url==='/api/default')return send(200,defaults);
                if(req.url==='/api/sizes'){
                    if(!playerRoot)return send(409,{error:'当前目录不是工程存档目录，不能读取玩家物品尺寸'});
                    return send(200,{ok:true,...readPlayerSizes(playerRoot)});
                }
                if(/^\/api\/history\/\d+\.json$/.test(req.url))
                    return send(200,validate(read(path.join(history,path.basename(req.url)))));
            }
            if(req.method!=='POST'||!['/api/save','/api/player/reset','/api/sizes'].includes(req.url))return send(404,{error:'未找到内容'});
            if(req.headers.origin!=='http://'+host||req.headers['content-type']!=='application/json')
                return send(403,{error:'请从工作台保存'});
            let len=0, chunks=[];
            for await(const chunk of req){
                len+=chunk.length;
                if(len>limits.maxFileBytes)return send(413,{error:'文件不能超过 1 MB'});
                chunks.push(chunk);
            }
            if(req.url==='/api/player/reset'){
                if(!playerRoot)return send(409,{error:'当前目录不是工程存档目录，不能重置玩家资料'});
                resetPlayerProfile(playerRoot);
                return send(200,{ok:true});
            }
            const parsed=JSON.parse(Buffer.concat(chunks).toString('utf8'));
            if(req.url==='/api/sizes'){
                if(!playerRoot)return send(409,{error:'当前目录不是工程存档目录，不能保存玩家物品尺寸'});
                return send(200,{ok:true,...savePlayerSizes(playerRoot,parsed)});
            }
            const {data,revision:base}=parsed;
            const output=validate(data);
            if(base!==revision())return send(409,{error:'其他窗口已更改配置。请先导出草稿，再刷新页面。'});
            const body=JSON.stringify(output,null,2)+'\n';
            if(Buffer.byteLength(body)>limits.maxFileBytes)return send(413,{error:'文件不能超过 1 MB'});
            fs.mkdirSync(history,{recursive:true});
            if(fs.existsSync(file))fs.copyFileSync(file,path.join(history,Date.now()+'.json'),fs.constants.COPYFILE_EXCL);
            const tmp=file+'.'+process.pid+'.tmp';
            fs.writeFileSync(tmp,body,'utf8');
            fs.renameSync(tmp,file);
            let playerWarning='';
            if(playerRoot){
                try{syncPlayerEquipment(playerRoot);}
                catch(error){playerWarning=error.code==='PLAYER_RESET_REQUIRED'?'玩家存档损坏，未更新 equipment.json。请使用「重置玩家资料」。':'玩家装备文件同步失败：'+error.message;}
            }
            return send(200,{revision:revision(),history:list(),playerWarning,playerSynced:!!playerRoot&&!playerWarning});
        }catch(e){return send(400,{error:e.message})}
    });
}

if(process.argv[1]===fileURLToPath(import.meta.url)){
    const port=47841;
    const url='http://127.0.0.1:'+port;
    const open=()=>{if(!process.argv.includes('--no-open'))spawn('rundll32.exe',['url.dll,FileProtocolHandler',url],{windowsHide:true,stdio:'ignore'}).unref()};
    const server=service(path.resolve(here,'../Saved/Balance'));
    server.on('error',async e=>{
        if(e.code==='EADDRINUSE'){
            try{const r=await fetch(url+'/api/data');if((await r.json()).data.version===4){open();return}}catch{}
        }
        console.error(e.message);process.exitCode=1;
    });
    server.listen(port,'127.0.0.1',()=>{console.log('Battle Legends Studio  '+url+'   Ctrl+C to stop');open()});
}

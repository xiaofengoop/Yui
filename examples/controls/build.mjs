// Exercise the independent control at its C boundary before packaging the page.
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs'
import {execFileSync} from 'node:child_process'
import {createHash} from 'node:crypto'
import assert from 'node:assert/strict'
import {fileURLToPath} from 'node:url'
process.chdir(fileURLToPath(new URL('../..',import.meta.url)))
const dir='build/controls/'
mkdirSync(dir,{recursive:true})
execFileSync(process.env.ZIG || 'zig', ['cc','-target','wasm32-freestanding',
  '-std=c17','-Oz','-Wall','-Wextra','-Werror','-Iinclude','-nostdlib',
  '-Wl,--no-entry','-Wl,--strip-all','-Wl,--export-memory',
  'core/popup.c','core/pointer.c','widgets/choice.c','widgets/choice_paint.c',
  'examples/controls/host.c','-o',dir+'controls.wasm'],{stdio:'inherit'})
const bytes=readFileSync(dir+'controls.wasm')
const module=new WebAssembly.Module(bytes)
assert.deepEqual(WebAssembly.Module.imports(module),[{module:'host',name:'paint',kind:'function'}])
const ops=[]
const create=()=>new WebAssembly.Instance(module,{host:{paint:(...args)=>ops.push(args)}}).exports
const vm=create(),other=create()
const mem=new Uint8Array(vm.memory.buffer)
const read=p=>new TextDecoder().decode(mem.subarray(p,mem.indexOf(0,p)))
const type=s=>{mem.set(new TextEncoder().encode(s+'\0'),vm.buffer());vm.edit()}
const value=()=>read(vm.value())
const {inspect,pointer,key}=vm
vm.layout(0,560,452)
other.layout(0,600,452)
assert.equal(value(),'ridge-2')
assert.equal(pointer(1,30,21,0),0)
assert.equal(pointer(1,200,70,0),1)
assert.equal(pointer(2,200,70,0),2)
assert.equal(inspect(0),1)
assert.equal(other.inspect(0),0)
type('青松')
assert.equal(read(vm.title(inspect(1))),'青松 · 轻量')
assert.equal(key(6),3)
assert.equal(value(),'pine-mini')
vm.layout(2,360,380)
key(10)
type('fast')
assert.equal(inspect(4),1)
assert.equal(key(6),3)
assert.equal(value(),'expedited')
key(10)
type('自定义-🚀')
assert.equal(key(6),3)
assert.equal(value(),'自定义-🚀')
key(10)
assert.equal(inspect(14),4)
assert.equal(key(7),4)
assert.equal(value(),'自定义-🚀')
vm.layout(3,560,452)
assert.equal(value(),'breeze')
key(10)
const x=inspect(11)+2,y=inspect(12)+12+inspect(13)
pointer(1,x,y,0)
assert.equal(pointer(2,x,y,0),3)
assert.equal(value(),'gust')
key(10)
assert.equal(pointer(1,32,75,0),5)
assert.equal(pointer(2,32,75,0),1)
assert.equal(pointer(1,32,75,0),0)
for(const [w,h] of [[248,180],[320,330],[680,440],[1280,550]]){
  for(let i=0;i<4;i++){
    vm.layout(i,w,h)
    if(!inspect(0))key(10)
    ops.length=0
    vm.draw(i%3,0)
    assert.ok(ops.length>=5)
    for(const [,x,y,width,height] of ops){
      assert.ok(x>=0&&x+width<=w&&y>=0&&y+height<=h,'out of viewport: '+[i,w,h,x,y,width,height])
    }
    key(7)
  }
}
const page=readFileSync('examples/controls/index.html','utf8').replaceAll('\r\n','\n')
  .replace('@@CONTROLS@@',bytes.toString('base64'))
const js=page.split('<script>')[1].split('</script>')[0]
const html=page.replace('@@HASH@@',createHash('sha256').update(js).digest('base64'))
assert.ok(!html.includes('@@'))
writeFileSync(dir+'Yui-Controls.html',html)
console.log('Independent control: '+bytes.length+' bytes, only host.paint imported. Input, UTF-8, focus, clipping, selection and instance isolation verified.')

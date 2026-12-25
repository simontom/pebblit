// Phone portal page script (Feature 5b): the browser twin of lib/pet_core/src/seal.* (WebCrypto is not
// available on a plain-HTTP origin, so SHA-256 / HMAC are plain JS). `PB` is pure (no DOM) and is tested by
// tools/portal_js_test.mjs against the same vectors as the C++ code; the rest is the page glue.
// The served <script> holds exactly kPortalScript, and its SHA-256 is the CSP script hash.
#include "portal_script.h"

namespace app {

const char kPortalScript[] PROGMEM = R"JS(
var PB=(function(){'use strict';
var K=[0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,
0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,
0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,
0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,
0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,
0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,
0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2];
function rr(x,n){return (x>>>n)|(x<<(32-n));}
function sha256(m){
  var l=m.length,n=((l+72)>>6)<<6,b=new Uint8Array(n),w=new Int32Array(64),o,i;
  b.set(m);b[l]=0x80;var bits=l*8;
  for(i=0;i<4;i++){b[n-1-i]=(bits>>>(8*i))&255;b[n-5-i]=(Math.floor(bits/4294967296)>>>(8*i))&255;}
  var h=[0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19];
  for(o=0;o<n;o+=64){
    for(i=0;i<16;i++)w[i]=b[o+4*i]<<24|b[o+4*i+1]<<16|b[o+4*i+2]<<8|b[o+4*i+3];
    for(i=16;i<64;i++){var x=w[i-15],y=w[i-2];
      w[i]=(w[i-16]+(rr(x,7)^rr(x,18)^(x>>>3))+w[i-7]+(rr(y,17)^rr(y,19)^(y>>>10)))|0;}
    var a=h[0],c=h[1],d=h[2],e=h[3],f=h[4],g=h[5],k=h[6],q=h[7];
    for(i=0;i<64;i++){
      var t1=(q+(rr(f,6)^rr(f,11)^rr(f,25))+((f&g)^(~f&k))+K[i]+w[i])|0;
      var t2=((rr(a,2)^rr(a,13)^rr(a,22))+((a&c)^(a&d)^(c&d)))|0;
      q=k;k=g;g=f;f=(e+t1)|0;e=d;d=c;c=a;a=(t1+t2)|0;}
    h[0]=(h[0]+a)|0;h[1]=(h[1]+c)|0;h[2]=(h[2]+d)|0;h[3]=(h[3]+e)|0;
    h[4]=(h[4]+f)|0;h[5]=(h[5]+g)|0;h[6]=(h[6]+k)|0;h[7]=(h[7]+q)|0;}
  var out=new Uint8Array(32);
  for(i=0;i<32;i++)out[i]=(h[i>>2]>>>(24-8*(i&3)))&255;
  return out;}
function cat(){var n=0,i,o;for(i=0;i<arguments.length;i++)n+=arguments[i].length;
  var r=new Uint8Array(n);for(i=0,o=0;i<arguments.length;i++){r.set(arguments[i],o);o+=arguments[i].length;}return r;}
function hmac(k,m){if(k.length>64)k=sha256(k);var ip=new Uint8Array(64),op=new Uint8Array(64);
  for(var i=0;i<64;i++){var x=k[i]||0;ip[i]=x^0x36;op[i]=x^0x5c;}
  return sha256(cat(op,sha256(cat(ip,m))));}
function utf8(s){return new TextEncoder().encode(s);}
function be32(v){return new Uint8Array([v>>>24&255,v>>>16&255,v>>>8&255,v&255]);}
function ks(key,nonce,data){for(var i=0,blk;i<data.length;i++){
  if(!(i&31))blk=hmac(key,cat(nonce,be32(i>>>5)));data[i]^=blk[i&31];}return data;}
function eq(a,b){if(a.length!==b.length)return false;var d=0;for(var i=0;i<a.length;i++)d|=a[i]^b[i];return d===0;}
var AL='0123456789ABCDEFGHJKMNPQRSTVWXYZ';
function keyFromText(t){t=String(t||'').toUpperCase().replace(/[\s-]/g,'').replace(/O/g,'0').replace(/[IL]/g,'1');
  if(t.length!==16)return null;var out=new Uint8Array(10),acc=0,bits=0,n=0;
  for(var i=0;i<16;i++){var v=AL.indexOf(t[i]);if(v<0)return null;acc=(acc<<5|v)&0xffff;bits+=5;
    if(bits>=8){bits-=8;out[n++]=(acc>>>bits)&255;}}
  return out;}
function derive(k){return{q:hmac(k,utf8('pebblit/v1/enc-q')),r:hmac(k,utf8('pebblit/v1/enc-r')),
  m:hmac(k,utf8('pebblit/v1/mac'))};}
function seal(keys,inner,ctr,nonce){var len=Math.ceil((inner.length+2)/128)*128,p=new Uint8Array(len);
  p[0]=inner.length>>8&255;p[1]=inner.length&255;p.set(inner,2);
  var head=cat(new Uint8Array([1]),nonce,be32(ctr)),c=ks(keys.q,nonce,p);
  var tag=hmac(keys.m,cat(utf8('Q'),head,c)).subarray(0,16);
  return{wire:cat(head,c,tag),nonce:nonce,tag:tag};}
function open(keys,req,buf){if(buf.length<528||(buf.length-16)%512)return null;
  var c=buf.subarray(0,buf.length-16),tag=buf.subarray(buf.length-16);
  if(!eq(hmac(keys.m,cat(utf8('R'),req.tag,c)).subarray(0,16),tag))return null;
  var p=ks(keys.r,req.nonce,new Uint8Array(c)),n=(p[p.length-4]<<24|p[p.length-3]<<16|p[p.length-2]<<8|p[p.length-1])>>>0;
  if(n+5>p.length)return null;return{status:p[0],content:p.subarray(1,1+n)};}
return{sha256:sha256,hmac:hmac,ks:ks,utf8:utf8,keyFromText:keyFromText,derive:derive,seal:seal,open:open};})();
if(typeof document!=='undefined')(function(){'use strict';
var keys=null,ctr=0,busy=false,pending=null,polls=0,poll=0,ss=window.sessionStorage,m=document.getElementById('m');
// A note: in the key card, or above the page (which stays usable). textContent only: never HTML.
function say(t){var e=document.getElementById('msg')||document.getElementById('note');
  if(!e){e=document.createElement('p');e.id='note';e.className='n';m.insertBefore(e,m.firstChild);}e.textContent=t;}
function askKey(t){keys=null;ss.removeItem('pbk');m.innerHTML=document.getElementById('kt0').innerHTML;
  var i=document.getElementById('kt'),b=document.getElementById('kb');i.disabled=b.disabled=false;if(t)say(t);}
function useKey(t){var k=PB.keyFromText(t);if(!k)return false;keys=PB.derive(k);ss.setItem('pbk',t);
  ctr=+(ss.getItem('pbc')||0);return true;}
// ctr is the replay guard (the board accepts only increasing values; it is 32-bit and would need 4e9
// requests to run out). A 409 carries the board's last value: resync and retry (twice, for racing tabs).
function send(k,inner,retries){retries=retries||0;ctr=Math.min(ctr+1,4294967295);ss.setItem('pbc',ctr);
  var req=PB.seal(k,PB.utf8(inner),ctr,crypto.getRandomValues(new Uint8Array(12)));
  return fetch('/x',{method:'POST',body:req.wire,cache:'no-store',credentials:'omit',
    headers:{'Content-Type':'application/octet-stream'}}).then(function(r){
    if(r.status===409)return r.text().then(function(t){if(retries>=2)throw new Error('busy');
      ctr=Math.max(ctr,parseInt(t,10)||0);return send(k,inner,retries+1);});
    if(r.status===401)throw new Error('key');
    if(r.status!==200)throw new Error('http');
    return r.arrayBuffer().then(function(a){var o=PB.open(k,req,new Uint8Array(a));if(!o)throw new Error('seal');return o;});});}
// Shows or hides the password being typed; the box always says which.
function reveal(on){var p=document.getElementById('wp'),b=document.getElementById('ps');
  if(p)p.type=on?'text':'password';if(b)b.checked=on;}
// `sent`: the request this answers. The answer to /wifi/add starts with empty fields; anything else keeps them.
function show(o,sent){if(o.status===2){say('Pebblit could not do that. Try again.');return;}
  if(o.status===1){var u=URL.createObjectURL(new Blob([o.content],{type:'application/octet-stream'})),
  a=document.createElement('a');a.href=u;a.download='pebblit.pblt';document.body.appendChild(a);a.click();a.remove();
  setTimeout(function(){URL.revokeObjectURL(u);},5000);return;}
  // What is being typed survives the redraw (another button, a poll that was already out).
  var ids=sent.indexOf('/wifi/add\n')?['nm','ws','wp']:['nm'],b=document.getElementById('ps'),on=!!(b&&b.checked),
  old=ids.map(function(i){var q=document.getElementById(i);
    return q&&{v:q.value,h:q.placeholder,f:document.activeElement===q};});
  m.innerHTML=new TextDecoder().decode(o.content);
  if(ids.length>1&&on)reveal(true);
  ids.forEach(function(i,n){var q=document.getElementById(i),w=old[n];
    if(q&&w){q.value=w.v;q.placeholder=w.h;if(w.f)q.focus();}});
  scanPoll();}
// While the board searches for networks (#scan), ask again shortly (one timer, at most 6 asks). It waits
// while a form is half filled or another request is out, so it never replaces what the user did.
function scanPoll(){clearTimeout(poll);if(!document.getElementById('scan')){polls=0;return;}if(polls>=6)return;
  poll=setTimeout(function(){var n=document.getElementById('ws'),p=document.getElementById('wp'),
      q=document.getElementById('nm');
    if(!document.getElementById('scan'))return;
    if(busy||pending||(n&&n.value)||(p&&p.value)||(q&&q.value))return scanPoll();
    polls++;go('/page\n');},2500);}
// One request at a time; a newer one waits (e.g. a new key from a QR scan while a request is out).
// Answers for a key that has been replaced meanwhile are ignored.
function go(inner){if(!keys)return;
  if(PB.utf8(inner).length>1400){say('That is too large to be a Pebblit backup.');return;}
  if(busy){pending=inner;return;}
  busy=true;var k=keys;send(k,inner).then(function(o){if(k===keys)show(o,inner);},function(e){
  if(k!==keys)return;
  if(e.message==='key')askKey('That key does not match the Pebblit. Scan the QR code again or type the key under it.');
  else if(e.message==='seal')say('The reply was damaged on the way. Try again.');
  else if(e.message==='busy')say('Pebblit is busy with another page. Try again.');
  else say('The Pebblit closed the portal or is out of reach. Open it again on the device.');}).then(done,done);}
// Always runs, even if rendering threw. Only the newest waiting request is kept (an older one is dropped).
function done(){busy=false;if(pending&&keys){var p=pending;pending=null;go(p);}}
document.addEventListener('submit',function(e){e.preventDefault();var f=e.target;
  if(f.id==='kf'){var t=document.getElementById('kt').value;if(useKey(t))go('/page\n');
    else say('A key has 16 letters and digits, like ABCD-EFGH-JKMN-PQRS.');return;}
  var x=f.getAttribute('data-x');if(!x)return;
  var d=new URLSearchParams(new FormData(f)).toString();if(x==='/wifi/add')reveal(false);go(x+'\n'+d);});
// Tapping Show password while typing: the focus goes back to the password, so the phone keyboard stays.
var typing=false;
document.addEventListener('mousedown',function(e){var p=document.getElementById('wp'),
    t=e.target.closest&&e.target.closest('[data-keep]');
  typing=!!(t&&p&&document.activeElement===p);if(typing)e.preventDefault();});
document.addEventListener('click',function(e){var t=e.target.closest&&e.target.closest('[data-pick]');
  if(t){var n=document.getElementById('ws'),p=document.getElementById('wp');n.value=t.getAttribute('data-pick');
    reveal(false);p.value='';p.placeholder=t.hasAttribute('data-open')?'No password: it is an open network':'Password';p.focus();return;}
  var b=e.target.closest&&e.target.closest('[data-get]');
  if(b){e.preventDefault();go(b.getAttribute('data-get')+'\n');}});
document.addEventListener('change',function(e){var f=e.target;
  if(f.id==='ps'){reveal(f.checked);if(typing)document.getElementById('wp').focus();typing=false;}
  if(f.id!=='f'||!f.files[0])return;var r=new FileReader();
  r.onload=function(){var b=new Uint8Array(r.result),t='';
    if(b[0]===80&&b[1]===66&&b[2]===76&&b[3]===84){for(var i=0;i<b.length;i++)t+=(b[i]<16?'0':'')+b[i].toString(16);}
    else t=new TextDecoder().decode(b);document.getElementById('h').value=t.trim();};
  r.readAsArrayBuffer(f.files[0]);});
function fromHash(){var h=location.hash.length>1?location.hash.slice(1):'';try{h=decodeURIComponent(h);}catch(e){}
  if(h)history.replaceState(null,'','/');return h;}
window.addEventListener('hashchange',function(){var h=fromHash();if(h&&useKey(h))go('/page\n');});
if(useKey(fromHash()||ss.getItem('pbk')||''))go('/page\n');else askKey('');})();
)JS";

}  // namespace app

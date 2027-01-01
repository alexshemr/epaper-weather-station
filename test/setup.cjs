const {chromium}=require('playwright');
const fs=require('node:fs');
const assert=require('node:assert/strict');
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try {
  const page=await browser.newPage({viewport:{width:375,height:800}});
  const html=fs.readFileSync('setup.html','utf8');
  page.setDefaultTimeout(3000);
  let language='ru',ap=false,saved,scans=0,searches=0,fixtureName='Cafe <img>';
  const errors=[];
  page.on('pageerror',err=>errors.push(err.message));
  await page.route('http://192.0.2.123/**',route=>{
   const request=route.request(),path=new URL(request.url()).pathname;
   if(path==='/')return route.fulfill({contentType:'text/html; charset=utf-8',body:html});
   const args=new URLSearchParams(request.postData());
   const send=(obj,status=200)=>route.fulfill({json:obj,status});
   if(path==='/language' && request.method()==='GET')return send({language});
   if(path==='/auth')return ap || args.get('pin')==='12345678'?send({token:'test'}):send({},403);
   assert.equal(args.get('token'),'test');
   if(path==='/language'){language=args.get('language');return send({language})}
   if(path==='/status')return send({online:!ap,hasWifi:!ap,ssid:ap?'':'DemoNet',label:'Гринвич',point:'51.4779, 0.0000',zone:0,ready:!ap,ppm:832,temp:23.1,rh:42,forecast:!ap,outside:1.3,wind:4.8});
   if(path==='/scan'){
    if(!scans++)return send({},202);
    return send([{name:fixtureName,rssi:-80},{name:'DemoNet',rssi:-34},{name:'DemoNet',rssi:-63},{name:'Дом',rssi:-46}]);
   }
   if(path==='/search'){
    if(!searches++)return send({},202);
    return send([{title:'Лондон, Гринвич',lat:51.4779,lon:0.0000},{title:'Гринвич, парк',lat:59.46,lon:40.11}]);
   }
   if(path==='/save'){saved=args;return send({ok:true});}
   return route.abort();
  });
  const base='http://192.0.2.123/';
  await page.goto(base);
  await page.waitForSelector('#pin');
  await page.fill('#pin','12345678');
  await page.click('#login button');
  await page.waitForSelector('#editor');
  await page.waitForSelector('#networks button');
  assert.equal(await page.locator('#networks button').count(),3);
  assert.match(await page.locator('#networks button').first().textContent(),/DemoNet/);
  assert(!await page.locator('#networks img').count());
  await page.selectOption('#language','en');
  await page.waitForSelector('html[lang=en] #save span:text-is("Save")');
  assert.equal(await page.inputValue('[name=label]'),'Гринвич');
  await page.waitForSelector('#refresh:enabled');
  await page.screenshot({path:'.pio/en-mobile.png',fullPage:true});
  await page.reload();
  await page.waitForSelector('html[lang=en] #editor');
  assert.equal(await page.textContent('#save'),'Save');
  await page.selectOption('#language','ru');
  await page.waitForSelector('html[lang=ru] #save span:text-is("Сохранить")');
  await page.waitForSelector('#refresh:enabled');
  fixtureName='Cafe';
  await page.click('#refresh');
  await page.getByText('Cafe',{exact:true}).waitFor();
  await page.getByText('Дом',{exact:true}).click();
  assert.equal(await page.inputValue('[name=ssid]'),'Дом');
  await page.click('#manual');
  await page.fill('[name=ssid]','HiddenNet');
  await page.fill('[name=pass]','12345678');
  await page.selectOption('#mode','address');
  await page.fill('#address','Гринвич');
  await page.waitForSelector('#places button');
  assert.equal(searches,2);
  await page.screenshot({path:'.pio/search.png',fullPage:true});
  await page.click('#save');
  assert(!saved);
  await page.locator('#places button').nth(1).click();
  await page.fill('[name=label]','Гринвич');
  await page.click('#save');
  await page.waitForSelector('#success');
  assert.equal(saved.get('pair'),'59.46, 40.11');
  assert.equal(saved.get('ssid'),'HiddenNet');
  assert.equal(saved.get('mode'),'coords');
  await page.evaluate(()=>sessionStorage.clear());
  await page.goto(base+'?qr#12345678');
  await page.waitForSelector('#editor');
  assert(!page.url().includes('#'));
  assert.match(await page.textContent('#outside'),/1.3/);
  await page.waitForSelector('#networks button');
  await page.screenshot({path:'.pio/mobile.png',fullPage:true});
  for(const width of [320,390,800]){
   await page.setViewportSize({width,height:800});
   assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  }
  ap=true;
  await page.evaluate(()=>sessionStorage.clear());
  await page.goto(base+'?ap');
  await page.waitForSelector('#editor');
  await page.selectOption('#mode','address');
  await page.fill('#address','Лондон');
  await page.waitForTimeout(1100);
  assert.equal(searches,2);
  await page.click('#save');
  assert.match(await page.textContent('#message'),/выберите сеть/i);
  await page.selectOption('#mode','coords');
  await page.fill('[name=pair]','51.4779, 0.0000');
  await page.fill('[name=label]','Гринвич');
  await page.locator('#networks button').first().click();
  await page.fill('[name=pass]','12345678');
  assert(await page.locator('#editor').evaluate(f=>f.checkValidity()));
  assert.deepEqual(errors,[]);
  console.log('portal OK');
 } finally {await browser.close();}
})().catch(err=>{console.error(err);process.exitCode=1});

// 彻底修复：逐字符扫描每个文件，在 bodyPara/h1/h2/h3/run 参数内部的裸 " 前加 \
const fs = require('fs');
const path = require('path');

const dir = __dirname;
const files = fs.readdirSync(dir).filter(f => f.endsWith('.js') && !['fix_all.js','fix_quotes.js'].includes(f));

const funcs = ['bodyPara(', 'h1(', 'h2(', 'h3(', 'run('];

for (const f of files) {
  const fp = path.join(dir, f);
  let content = fs.readFileSync(fp, 'utf8');
  let changed = false;
  
  // 遍历每个函数调用
  for (const fn of funcs) {
    let searchFrom = 0;
    while (true) {
      const idx = content.indexOf(fn, searchFrom);
      if (idx === -1) break;
      
      // 找到 fn( 后面的第一个 "
      const strStart = content.indexOf('"', idx + fn.length);
      if (strStart === -1) { searchFrom = idx + 1; continue; }
      
      // 从 strStart 开始找对应的闭合 "（跳过已转义的 \"）
      let strEnd = -1;
      for (let i = strStart + 1; i < content.length; i++) {
        if (content[i] === '"' && content[i-1] !== '\\') {
          strEnd = i;
          break;
        }
      }
      if (strEnd === -1) { searchFrom = strStart + 1; continue; }
      
      // 检查 strStart 和 strEnd 之间有没有裸 "
      const inner = content.substring(strStart + 1, strEnd);
      if (inner.includes('"')) {
        // 有问题！修复
        // 把 inner 里所有裸 " 替换为 \"
        let fixed = '';
        for (let i = 0; i < inner.length; i++) {
          if (inner[i] === '"' && (i === 0 || inner[i-1] !== '\\')) {
            fixed += '\\"';
          } else {
            fixed += inner[i];
          }
        }
        content = content.substring(0, strStart + 1) + fixed + content.substring(strEnd);
        changed = true;
        // 修复后继续往后找
        searchFrom = strStart + 1 + fixed.length;
      } else {
        searchFrom = strEnd + 1;
      }
    }
  }
  
  if (changed) {
    fs.writeFileSync(fp, content, 'utf8');
    console.log(f, '✓ 已修复');
  } else {
    console.log(f, '✓ 无问题');
  }
}
console.log('完成');

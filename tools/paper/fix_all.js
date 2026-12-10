// 彻底修复所有 .js 文件里 bodyPara/h1/h2/h3/run 参数内部的裸英文双引号
const fs = require('fs');
const path = require('path');

const dir = __dirname;
const files = fs.readdirSync(dir).filter(f => f.endsWith('.js') && f !== 'fix_all.js' && f !== 'fix_quotes.js');

for (const f of files) {
  const fp = path.join(dir, f);
  let content = fs.readFileSync(fp, 'utf8');
  
  // 遍历每个 bodyPara/run/h1/h2/h3 等调用
  // 匹配模式：函数名("...") 
  // 找到所有函数调用，然后在内部把裸 " 替换为 \"
  
  const funcs = ['bodyPara', 'h1', 'h2', 'h3', 'run'];
  let changed = false;
  
  for (const fn of funcs) {
    // 找到所有 fn("...") 或者 fn(`...`) 或者 fn("...{...}...")
    // 简单做法：找到 fn(" 开头的字符串，然后找对应的闭合 ")
    // 但要注意转义的 \"
    
    // 更好的做法：用正则逐行处理
    const lines = content.split('\n');
    const newLines = lines.map(line => {
      // 如果这一行包含 bodyPara("...") 等
      if (!line.includes(fn + '("')) return line;
      
      // 找到 fn(" 后面直到 ") 之间的内容
      // 但要小心已经转义的 \"
      const match = line.match(new RegExp(fn + '\\("((?:[^"\\\\]|\\\\.)*)"\\)'));
      if (!match) return line;
      
      let inner = match[1];
      let modified = false;
      
      // 把 inner 里所有尚未转义的裸 " 找出来，转义
      // 遍历每个字符，如果遇到 " 且前面不是 \，就转义
      let fixed = '';
      for (let i = 0; i < inner.length; i++) {
        if (inner[i] === '"' && (i === 0 || inner[i-1] !== '\\')) {
          fixed += '\\"';
          modified = true;
        } else {
          fixed += inner[i];
        }
      }
      
      if (modified) {
        changed = true;
        line = line.substring(0, match.index + fn.length + 2) + fixed + line.substring(match.index + match[0].length - 1);
      }
      
      return line;
    });
    
    if (changed) {
      content = newLines.join('\n');
    }
  }
  
  if (changed) {
    fs.writeFileSync(fp, content, 'utf8');
    console.log(f, '✓ 已修复嵌套引号');
  } else {
    console.log(f, '✓ 无问题');
  }
}
console.log('全部完成');

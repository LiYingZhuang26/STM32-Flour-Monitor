// 修复 JS 字符串里嵌套英文双引号问题
const fs = require('fs');
const path = require('path');

const files = [
  'chapter1.js', 'chapter2_3.js', 'chapter4.js', 'chapter5.js', 'chapter6_7.js', 'front_pages.js', 'styles.js'
];

for (const f of files) {
  const fp = path.join(__dirname, f);
  if (!fs.existsSync(fp)) continue;
  let content = fs.readFileSync(fp, 'utf8');
  let changed = false;

  // 找出所有 bodyPara/run/h1/h2/h3 的双引号参数，用正则替换内部英文双引号为转义的 \"
  // 策略：把 "开头，") 结尾的参数里的 " 替换为 \"
  // 简单做法：把内容里所有连续的 bodyPara("..."") 等参数内部的裸 " 替换为转义

  // 匹配模式：函数名("...内容里可能有"这样的"..."")
  // 用更简单的方法：把每个函数参数里的 " 转义

  const funcs = ['bodyPara', 'h1', 'h2', 'h3', 'run', 'emptyLine'];
  for (const fn of funcs) {
    // 匹配 fn("...") 但要小心字符串边界
    const regex = new RegExp('(' + fn + '\\()\\("([^"\\\\]*(?:\\\\.[^"\\\\]*)*)"\\)', 'g');
    content = content.replace(regex, (match, p1, inner) => {
      // inner 是函数参数里的字符串内容，内部可能有裸的 "
      // 但实际上 match 已经正确闭合了，这个正则只匹配了正确闭合的
      return match; // 不修改，只是测试
    });
  }

  // 更直接的方法：手动替换已知的问题模式
  // "事后减灾" -> \"事后减灾\"
  const patterns = [
    [/从"事后减灾"向/g, '从\\"事后减灾\\"向'],
    [/采用"感知/g, '采用\\"感知'],
    [/"感知—决策/g, '\\"感知—决策'],
    [/"感知层/g, '\\"感知层'],
    [/"STM32 \+ 多传感器/g, '\\"STM32 + 多传感器'],
    [/"先清零后按序置位/g, '\\"先清零后按序置位'],
    [/"四层架构/g, '\\"四层架构'],
    [/（"数据/g, '（\\"数据'],
    [/的"数据/g, '的\\"数据'],
    [/"0xFFFF/g, '\\"0xFFFF'],
  ];

  for (const [re, repl] of patterns) {
    const newContent = content.replace(re, repl);
    if (newContent !== content) { changed = true; content = newContent; }
  }

  // 最后做一个通用处理：把所有 bodyPara("...
  // 不对，应该是把参数内部尚未转义的 " 找出来

  fs.writeFileSync(fp, content, 'utf8');
  console.log(f, changed ? '✓ 已修复' : '无问题');
}
console.log('完成');

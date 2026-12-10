const fs = require('fs');
const { PDFParse } = require('pdf-parse');

const files = [
  {
    src: 'c:\\Users\\27718\\.trae-cn\\attachments\\6b0ccef9ab57f04f0759571b\\ddc32fc8-7ae6-4bdb-abdd-896b5a4ad449_984c7e2c-52ca-4a03-bb0a-51bfbf7e84fc_17.计算机工程学院-物联网工程-钟裕街-毕业设计(1).pdf',
    out: 'sample1.txt',
    label: '论文1-钟裕街'
  },
  {
    src: 'c:\\Users\\27718\\.trae-cn\\attachments\\6b0ccef9ab57f04f0759571b\\23bca20a-1b1c-4ae1-bb06-a12eaac68eac_47090549-e40e-49bb-8533-529f4d9ff29b_16.计算机工程学院-物联网工程-杨依婷-毕业设计(1).pdf',
    out: 'sample2.txt',
    label: '论文2-杨依婷'
  }
];

async function run() {
  for (const f of files) {
    console.log('=== ' + f.label + ' ===');
    try {
      const buf = fs.readFileSync(f.src);
      const u8 = new Uint8Array(buf);
      const parser = new PDFParse(u8);
      const result = await parser.getText();
      console.log('结果类型:', typeof result, Object.keys(result || {}));
      if (result.text) {
        console.log('总字符数:', result.text.length);
        fs.writeFileSync(f.out, result.text, 'utf8');
        console.log('已保存');
        console.log('--- 前3000字符预览 ---');
        console.log(result.text.substring(0, 3000));
      } else {
        console.log('无 text 字段, 直接打印 result:');
        console.log(JSON.stringify(result).substring(0, 2000));
      }
    } catch (e) {
      console.error('ERROR:', e.message);
      console.error(e.stack);
    }
  }
}

run();

// ============ 主生成脚本：组装所有章节生成完整论文 ============
const { Document, Packer, PageNumber, Header, Footer } = require('docx');
const fs = require('fs');
const path = require('path');

// 导入所有章节模块
const { coverAndFrontPages } = require('./front_pages');
const { chapter1 } = require('./chapter1');
const { chapter2And3 } = require('./chapter2_3');
const { chapter4 } = require('./chapter4');
const { chapter5 } = require('./chapter5');
const { chapter6_7_refs } = require('./chapter6_7');

async function buildPaper() {
  console.log('开始组装论文...');
  const children = [];

  console.log('  添加封面和前页...');
  children.push(...coverAndFrontPages());

  console.log('  添加第1章引言...');
  children.push(...chapter1());

  console.log('  添加第2-3章...');
  children.push(...chapter2And3());

  console.log('  添加第4章硬件设计...');
  children.push(...chapter4());

  console.log('  添加第5章软件设计...');
  children.push(...chapter5());

  console.log('  添加第6-7章+参考文献+致谢...');
  children.push(...chapter6_7_refs());

  console.log('共生成段落数:', children.length);

  const doc = new Document({
    styles: {
      default: {
        document: {
          run: {
            font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" },
            size: 24,
          }
        }
      },
      paragraphStyles: [
        { id: "Heading1", name: "Heading 1", basedOn: "Normal", next: "Normal", quickFormat: true,
          run: { size: 32, bold: true, font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" } },
          paragraph: { spacing: { before: 360, after: 200, line: 360 }, outlineLevel: 0, keepNext: false, keepLines: false } },
        { id: "Heading2", name: "Heading 2", basedOn: "Normal", next: "Normal", quickFormat: true,
          run: { size: 28, bold: true, font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" } },
          paragraph: { spacing: { before: 280, after: 160, line: 360 }, outlineLevel: 1, keepNext: false, keepLines: false } },
        { id: "Heading3", name: "Heading 3", basedOn: "Normal", next: "Normal", quickFormat: true,
          run: { size: 26, bold: true, font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" } },
          paragraph: { spacing: { before: 200, after: 120, line: 360 }, outlineLevel: 2, keepNext: false, keepLines: false } },
      ]
    },
    sections: [{
      properties: {
        page: {
          size: { width: 11906, height: 16838 },  // A4
          margin: { top: 1440, right: 1440, bottom: 1440, left: 1440 }
        }
      },
      headers: {
        default: new Header({
          children: [{
            text: "湛江科技学院本科毕业论文",
            alignment: "right",
            run: { font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" }, size: 18 }
          }]
        })
      },
      footers: {
        default: new Footer({
          children: [{
            children: [{ text: "第 ", run: { size: 18 } }, { children: [PageNumber.CURRENT] }, { text: " 页 / 共 ", run: { size: 18 } }, { children: [PageNumber.TOTAL_PAGES] }, { text: " 页", run: { size: 18 } }],
            alignment: "center",
            run: { font: { ascii: "Times New Roman", hAnsi: "Times New Roman", eastAsia: "Microsoft YaHei" }, size: 18 }
          }]
        })
      },
      children
    }]
  });

  console.log('开始打包文档...');
  const buffer = await Packer.toBuffer(doc);
  const outPath = path.join(__dirname, '..', '..', '基于STM32与机智云的面粉厂环境监测系统-毕业论文初稿.docx');
  fs.writeFileSync(outPath, buffer);
  console.log('✅ 论文生成成功！');
  console.log('文件大小:', (buffer.length / 1024).toFixed(1), 'KB');
  console.log('输出路径:', outPath);
}

buildPaper().catch(e => { console.error('生成失败:', e); process.exit(1); });

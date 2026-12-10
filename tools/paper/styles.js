// ============ 公共样式和工具函数 ============
const { Paragraph, TextRun, AlignmentType, HeadingLevel, BorderStyle, PageBreak, 
        Header, Footer, PageNumber } = require('docx');

// CJK 字体配置（Windows 环境用微软雅黑）
const FONT_CJK = "Microsoft YaHei";
const FONT_EN = "Times New Roman";

// 生成 CJK 兼容的 TextRun
function run(text, opts = {}) {
  return new TextRun({
    text,
    font: { ascii: FONT_EN, hAnsi: FONT_EN, eastAsia: FONT_CJK },
    size: opts.size || 24,       // 单位: 半磅, 24 = 12pt
    bold: opts.bold || false,
    italics: opts.italics || false,
    color: opts.color || "000000",
    ...opts
  });
}

// 正文段落（首行缩进2字符）
function bodyPara(text, opts = {}) {
  return new Paragraph({
    indent: { firstLine: 480 },
    spacing: { before: 60, after: 60, line: 360 },
    children: [run(text, { size: 24, ...opts })],
    ...opts
  });
}

// 一级标题
function h1(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_1,
    spacing: { before: 360, after: 200, line: 360 },
    children: [run(text, { size: 32, bold: true })],
  });
}

// 二级标题
function h2(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_2,
    spacing: { before: 280, after: 160, line: 360 },
    children: [run(text, { size: 28, bold: true })],
  });
}

// 三级标题
function h3(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_3,
    spacing: { before: 200, after: 120, line: 360 },
    children: [run(text, { size: 26, bold: true })],
  });
}

// 空行
function emptyLine() {
  return new Paragraph({ children: [run(" ", { size: 24 })] });
}

module.exports = { run, bodyPara, h1, h2, h3, emptyLine, FONT_CJK, FONT_EN };

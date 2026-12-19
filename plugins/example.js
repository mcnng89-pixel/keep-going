/**
 * 示例插件
 *
 * 用法：把 .js 文件放进本目录，重启 Keep Going，
 * 在页面「设置 → 插件」里勾选启用。
 *
 * 导出的形状：
 *   module.exports = {
 *     name: '显示名',
 *     description: '一句话说明',
 *     tools: [{
 *       name: 'tool_name',            // 模型实际看到的工具名是 文件名__tool_name
 *       description: '给模型看的说明',
 *       parameters: { type: 'object', properties: {} },
 *       run: async (args) => '返回字符串'
 *     }]
 *   }
 */
module.exports = {
  name: '示例插件',
  description: '演示怎么扩展工具',
  tools: [
    {
      name: 'now',
      description: '返回本机当前时间。',
      parameters: { type: 'object', properties: {} },
      run: async () => '本机时间：' + new Date().toLocaleString('zh-CN')
    },
    {
      name: 'echo',
      description: '把传入的文字原样返回。',
      parameters: {
        type: 'object',
        properties: { text: { type: 'string', description: '要回显的文字' } },
        required: ['text']
      },
      run: async (args) => String(args.text || '')
    }
  ]
};

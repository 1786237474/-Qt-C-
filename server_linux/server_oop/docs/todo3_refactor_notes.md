# Todo3 Refactor Notes

## 新职责划分

- ChatServer 负责网络收发、包分发、登录态检查、推送与错误码映射。
- AuthService 负责注册与登录入口。
- ConversationService 负责同步快照、历史、已读、未读与群信息更新入口。
- FriendService 负责加好友、建群、邀请与好友 ID 查询入口。
- MessageService 负责私聊/群聊发送入口。

## 从 UserRepository 迁出的逻辑

- 业务调用入口已从 ChatServer 迁出到四个 Service：
  - register/login -> AuthService
  - fetchBootstrap/fetchHistory/markConversationRead/queryConversationUnread/renameGroupTitle -> ConversationService
  - addFriendByAccount/createGroup/inviteGroupMembers/queryFriendIds -> FriendService
  - sendDirectMessage/sendGroupMessage -> MessageService

## 收口与去重

- ChatServer 中业务分支 SQL/仓储调用已收口到 Service 调用，减少控制层业务细节。
- 事务提交失败路径去除了 commitTransaction 内部隐式 rollback，统一由调用方显式 rollback，避免重复回滚。

## 保持不变的兼容行为

- 普通响应外观保持为 {ok, code, message, data}。
- 事件外观保持为 {event, data}。
- 请求格式兼容行为保持不变。
- 客户端可见协议字段和消息类型保持不变。

## 验证

- 构建通过：chat_server_oop
- 测试通过：server_oop_integration_test

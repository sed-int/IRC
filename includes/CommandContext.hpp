#ifndef COMMANDCONTEXT_HPP
#define COMMANDCONTEXT_HPP
class ChatService;
class Server;
struct CommandContext
{
    ChatService& chat;
    Server& server;
    CommandContext(ChatService& service, Server& connectionServer)
        : chat(service), server(connectionServer) {}
};
#endif

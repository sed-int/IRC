# Repository, messaging and command design

Approved by the user: C++98; pure virtual UserRepository and ChannelRepository with hidden in-memory implementations; no singleton access. User records have no channel list. Each channel owns map<UserId, ChannelMember> (operator flag) and a separate invitation set. ChannelRepository provides both member and user-channel queries by value.

ChatService receives both repositories and MessageSender by constructor, coordinates IRC state changes, recipient selection and reply formatting. Repositories never call each other or networking. MessageSender sends one CRLF-free IRC line to one user or a vector of users; batch delivery deduplicates IDs, continues on an unavailable recipient and returns accepted recipient count. SocketMessageSender queues output, not synchronous delivery. An explicit output queue separates sender and network lifetimes without a circular constructor dependency.

ICommand has virtual Execute(const Message&) and destructor. A non-owning, instance-scoped dispatcher maps names to concrete command objects. The application owns repositories and collaborators via scoped objects/RAII. Server handles kqueue, parsing and connection lifecycle; signal handlers only set a flag. Preserve existing CLI and supported commands, with regression fixes for lifecycle/index defects exposed during work.

README commit 1f273e0 remains on docs/readme-guide. Work in refactor/explicit-state-commands. No push or merge. The user requested discarding previous refactoring drafts.

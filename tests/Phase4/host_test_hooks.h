#ifndef ITIDY_HOST_TEST_HOOKS_H
#define ITIDY_HOST_TEST_HOOKS_H

struct Library *itidy_test_open_library(const char *name, ULONG version);
void itidy_test_close_library(struct Library *library);
struct MsgPort *itidy_test_create_port(void);
void itidy_test_delete_port(struct MsgPort *port);
struct MsgPort *itidy_test_find_port(const char *name);
UBYTE *itidy_test_create_argstring(UBYTE *text, ULONG length);
void itidy_test_reply(struct Message *message);
void itidy_test_registration_barrier(void);

#undef OpenLibrary
#undef CloseLibrary
#undef CreateMsgPort
#undef DeleteMsgPort
#undef FindPort
#undef CreateArgstring
#undef ReplyMsg
#define OpenLibrary(name, version) itidy_test_open_library((const char *)(name), (version))
#define CloseLibrary(library) itidy_test_close_library(library)
#define CreateMsgPort() itidy_test_create_port()
#define DeleteMsgPort(port) itidy_test_delete_port(port)
#define FindPort(name) itidy_test_find_port((const char *)(name))
#define CreateArgstring(text, length) itidy_test_create_argstring((text), (length))
#define ReplyMsg(message) itidy_test_reply(message)

#endif

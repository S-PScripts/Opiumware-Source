namespace WebSocket
{
    static std::shared_ptr<Structures::WSConnection> GetConnection(int Id)
    {
        std::lock_guard<std::mutex> lock(ConnectionsMutex);
        const auto It = WSConnections.find(Id);
        if (It == WSConnections.end())
            return nullptr;

        return It->second;
    }

    static void ReleaseConnectionRefs(const std::shared_ptr<Structures::WSConnection> &SocketConnection)
    {
        if (!SocketConnection)
            return;

        lua_State *Thread = SocketConnection->OwnerThread;
        if (!Thread || !IsValidPointer((void *)Thread) || !IsValidPointer((void *)Thread->global))
            return;

        int WrapperRef = 0;
        int ThreadRef = 0;
        {
            std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
            WrapperRef = SocketConnection->WrapperRef;
            ThreadRef = SocketConnection->OwnerThreadRef;
            SocketConnection->WrapperRef = 0;
            SocketConnection->OwnerThreadRef = 0;
        }

        if (WrapperRef != 0)
            lua_unref(Thread, WrapperRef);

        if (ThreadRef != 0)
            lua_unref(Thread, ThreadRef);
    }

    static void Fire(lua_State *L, int WrapperRef, const char *FieldName, const std::function<int(lua_State *)> &PushArguments)
    {
        if (!IsValidPointer((void *)L) || !IsValidPointer((void *)L->global) || WrapperRef == 0)
            return;

        lua_getref(L, WrapperRef);
        if (!lua_istable(L, -1))
        {
            lua_pop(L, 1);
            return;
        }

        lua_getfield(L, -1, FieldName);
        if (!lua_isuserdata(L, -1))
        {
            lua_pop(L, 2);
            return;
        }

        lua_remove(L, -2);
        lua_getfield(L, -1, OBF("Fire"));
        lua_pushvalue(L, -2);
        int ArgumentCount = 1;
        if (PushArguments)
            ArgumentCount += PushArguments(L);

        const int Status = lua_pcall(L, ArgumentCount, 0, 0);
        if (Status != LUA_OK)
        {
            luaL_error(L, "%s", lua_tostring(L, -1));
            lua_pop(L, 1);
        }

        lua_pop(L, 1);
    }

    static void QueueMessage(const std::shared_ptr<Structures::WSConnection> &SocketConnection, std::string Message, bool IsBinary)
    {
        if (!SocketConnection)
            return;

        Yielding::YieldMap.enqueue([SocketConnection, Message = std::move(Message), IsBinary]() mutable
                                   {
            lua_State *L = SocketConnection->OwnerThread;
            if (!IsValidPointer((void *)L) || !IsValidPointer((void *)L->global))
                return;

            int WrapperRef = 0;
            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                if (!SocketConnection->Connected || SocketConnection->CloseQueued)
                    return;

                WrapperRef = SocketConnection->WrapperRef;
            }

            Fire(L, WrapperRef, OBF("OnMsgBindable"), [Message = std::move(Message), IsBinary](lua_State *LuaState) mutable
            {
                lua_pushlstring(LuaState, Message.data(), Message.size());
                lua_pushboolean(LuaState, IsBinary);
                return 2;
            }); });
    }

    static void QueueClose(const std::shared_ptr<Structures::WSConnection> &SocketConnection, uint16_t Code, std::string Reason)
    {
        if (!SocketConnection)
            return;

        Yielding::YieldMap.enqueue([SocketConnection, Code, Reason = std::move(Reason)]() mutable
                                   {
            lua_State *L = SocketConnection->OwnerThread;
            if (!IsValidPointer((void *)L) || !IsValidPointer((void *)L->global))
                return;

            int WrapperRef = 0;
            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                WrapperRef = SocketConnection->WrapperRef;
            }

            if (WrapperRef != 0)
            {
                lua_getref(L, WrapperRef);
                if (lua_istable(L, -1))
                {
                    lua_pushboolean(L, false);
                    lua_setfield(L, -2, OBF("Connected"));
                }
                lua_pop(L, 1);
            }
            
            Fire(L, WrapperRef, OBF("OnCloseBindable"), [Reason = std::move(Reason), Code](lua_State *LuaState) mutable
            {
                lua_pushinteger(LuaState, Code);
                lua_pushlstring(LuaState, Reason.data(), Reason.size());
                return 2;
            });

            ReleaseConnectionRefs(SocketConnection);

            std::shared_ptr<ix::WebSocket> Socket;
            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                Socket = std::move(SocketConnection->Socket);
                SocketConnection->Socket.reset();
            }

            std::thread([Socket = std::move(Socket)]() mutable
            {
                Socket.reset();
            }).detach(); });
    }

    static void CloseAll()
    {
        std::vector<std::shared_ptr<Structures::WSConnection>> ActiveConnections;
        {
            std::lock_guard<std::mutex> lock(ConnectionsMutex);
            ActiveConnections.reserve(WSConnections.size());
            for (const auto &[Id, SocketConnection] : WSConnections)
                ActiveConnections.push_back(SocketConnection);

            WSConnections.clear();
        }

        for (const auto &SocketConnection : ActiveConnections)
        {
            if (!SocketConnection)
                continue;

            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                SocketConnection->Connected = false;
                SocketConnection->CloseQueued = true;
                SocketConnection->ManualCloseRequested = true;
            }

            ReleaseConnectionRefs(SocketConnection);

            std::shared_ptr<ix::WebSocket> Socket;
            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                Socket = std::move(SocketConnection->Socket);
                SocketConnection->Socket.reset();
            }

            std::thread([Socket = std::move(Socket)]() mutable
                        {
                if (Socket)
                    Socket->stop();

                Socket.reset(); })
                .detach();
        }
    }

    int WSSend(lua_State *L)
    {
        const int Id = lua_tointeger(L, lua_upvalueindex(1));
        const auto SocketConnection = GetConnection(Id);
        if (!SocketConnection)
            luaL_error(L, "%s", OBF("websocket is closed"));

        int ArgumentIndex = 1;
        if (!lua_isstring(L, 1))
            ArgumentIndex = 2;

        luaL_argexpected(L, lua_isstring(L, ArgumentIndex), ArgumentIndex, OBF("string"));
        if (!lua_isnoneornil(L, ArgumentIndex + 1))
            luaL_argexpected(L, lua_isboolean(L, ArgumentIndex + 1), ArgumentIndex + 1, OBF("boolean"));

        size_t Length = 0;
        const char *Data = lua_tolstring(L, ArgumentIndex, &Length);
        const bool IsBinary = !lua_isnoneornil(L, ArgumentIndex + 1) && lua_toboolean(L, ArgumentIndex + 1);

        std::shared_ptr<ix::WebSocket> Socket;
        {
            std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
            if (!SocketConnection->Connected || SocketConnection->ManualCloseRequested || !SocketConnection->Socket)
                luaL_error(L, "%s", OBF("websocket is closed"));

            Socket = SocketConnection->Socket;
        }

        const ix::WebSocketSendInfo Result = Socket->send(std::string(Data, Length), IsBinary);
        if (!Result.success)
            luaL_error(L, "%s", OBF("failed to send websocket frame"));

        return 0;
    }

    int WSClose(lua_State *L)
    {
        const int Id = lua_tointeger(L, lua_upvalueindex(1));
        const auto SocketConnection = GetConnection(Id);
        if (!SocketConnection)
        {
            if (lua_istable(L, 1))
            {
                lua_pushboolean(L, false);
                lua_setfield(L, 1, OBF("Connected"));
            }
            return 0;
        }

        std::shared_ptr<ix::WebSocket> Socket;
        bool ShouldClose = false;
        {
            std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
            if (SocketConnection->Closed || !SocketConnection->Socket)
                return 0;

            if (!SocketConnection->ManualCloseRequested)
            {
                SocketConnection->ManualCloseRequested = true;
                Socket = SocketConnection->Socket;
                ShouldClose = true;
            }
        }

        auto WaitForClose = [SocketConnection, Socket = std::move(Socket), ShouldClose]() mutable
        {
            if (ShouldClose && Socket)
            {
                const auto Deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
                while (Socket->bufferedAmount() != 0 && std::chrono::steady_clock::now() < Deadline)
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));

                Socket->close();
            }

            std::unique_lock<std::mutex> lock(SocketConnection->Mutex);
            SocketConnection->Condition.wait_for(
                lock,
                std::chrono::seconds(5),
                [&SocketConnection]()
                {
                    return SocketConnection->Closed;
                });
        };

        return Yielding::Yield(L, [WaitForClose = std::move(WaitForClose)]() mutable -> Yielding::YieldingFunction
                               {
            WaitForClose();
            return [](lua_State *L) -> int
            {
                return 0;
            }; });
    }

    int connect(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        if (!lua_isnoneornil(L, 2))
            luaL_argexpected(L, lua_istable(L, 2), 2, OBF("table"));
        if (!lua_isnoneornil(L, 3))
            luaL_argexpected(L, lua_isnumber(L, 3), 3, OBF("number"));

        const uintptr_t CurrentDataModel = DataModel.load();
        if (!CurrentDataModel || *(uintptr_t *)(CurrentDataModel + Offsets::Workspace) == 0)
            return 0;

        size_t UrlLength;
        const char *UrlData = lua_tolstring(L, 1, &UrlLength);
        std::string Url = std::string(UrlData, UrlLength);
        int Timeout = 10;
        ix::WebSocketHttpHeaders Headers;

        if (lua_istable(L, 2))
        {
            int HeadersType = lua_getfield(L, 2, OBF("Headers"));
            if (HeadersType == LUA_TTABLE)
            {
                lua_pushnil(L);
                while (lua_next(L, -2))
                {
                    if (lua_isstring(L, -2) && lua_isstring(L, -1))
                        Headers.emplace(lua_tostring(L, -2), lua_tostring(L, -1));
                    lua_pop(L, 1);
                }
            }
            lua_pop(L, 1);

            std::string CookieHeader;
            int CookiesType = lua_getfield(L, 2, OBF("Cookies"));
            if (CookiesType == LUA_TTABLE)
            {
                lua_pushnil(L);
                while (lua_next(L, -2))
                {
                    if (lua_isstring(L, -2) && lua_isstring(L, -1))
                    {
                        if (!CookieHeader.empty())
                            CookieHeader.append(OBF("; "));

                        CookieHeader.append(lua_tostring(L, -2));
                        CookieHeader.push_back('=');
                        CookieHeader.append(lua_tostring(L, -1));
                    }
                    lua_pop(L, 1);
                }
            }
            lua_pop(L, 1);

            if (!CookieHeader.empty())
            {
                const auto It = Headers.find(OBF("Cookie"));
                if (It == Headers.end() || It->second.empty())
                    Headers[OBF("Cookie")] = std::move(CookieHeader);
                else
                    Headers[OBF("Cookie")] = It->second + OBF("; ") + CookieHeader;
            }
        }

        if (lua_isnumber(L, 3))
        {
            Timeout = std::max(1, (int)luaL_checknumber(L, 3));
        }

        const bool DisableCertVerification = Url.rfind(OBF("wss://"), 0) == 0;

        if (Url.rfind(OBF("ws://"), 0) != 0 && Url.rfind(OBF("wss://"), 0) != 0)
            luaL_error(L, "%s", OBF("Invalid ws protocol (ws:// and wss:// are the only protocols supported.)"));

        if (Url == OBF("ws://") || Url == OBF("wss://"))
            luaL_error(L, "%s", OBF("Invalid ws url provided"));

        auto SocketConnection = std::make_shared<Structures::WSConnection>();
        SocketConnection->Id = NextConnectionId.fetch_add(1);
        SocketConnection->OwnerThread = lua_newthread(L);
        SocketConnection->OwnerThreadRef = lua_ref(L, -1);
        lua_pop(L, 1);
        luaL_sandboxthread(SocketConnection->OwnerThread);
        SetIdentity(SocketConnection->OwnerThread, 8);

        lua_State *Thread = SocketConnection->OwnerThread;

        lua_newtable(Thread);
        const int WrapperIndex = lua_gettop(Thread);

        lua_pushinteger(Thread, SocketConnection->Id);
        lua_pushcclosure(Thread, WSSend, nullptr, 1);
        lua_setfield(Thread, WrapperIndex, OBF("Send"));

        lua_pushinteger(Thread, SocketConnection->Id);
        lua_pushcclosure(Thread, WSClose, nullptr, 1);
        lua_setfield(Thread, WrapperIndex, OBF("Close"));

        lua_pushboolean(Thread, false);
        lua_setfield(Thread, WrapperIndex, OBF("Connected"));

        lua_getglobal(Thread, OBF("Instance"));
        lua_getfield(Thread, -1, OBF("new"));
        lua_pushstring(Thread, OBF("BindableEvent"));
        if (lua_pcall(Thread, 1, 1, 0) != LUA_OK)
            luaL_error(Thread, "%s", lua_tostring(Thread, -1));
        lua_remove(Thread, -2);
        lua_pushvalue(Thread, -1);
        lua_setfield(Thread, WrapperIndex, OBF("OnMsgBindable"));
        lua_getfield(Thread, -1, OBF("Event"));
        lua_setfield(Thread, WrapperIndex, OBF("OnMessage"));
        lua_pop(Thread, 1);

        lua_getglobal(Thread, OBF("Instance"));
        lua_getfield(Thread, -1, OBF("new"));
        lua_pushstring(Thread, OBF("BindableEvent"));
        if (lua_pcall(Thread, 1, 1, 0) != LUA_OK)
            luaL_error(Thread, "%s", lua_tostring(Thread, -1));
        lua_remove(Thread, -2);
        lua_pushvalue(Thread, -1);
        lua_setfield(Thread, WrapperIndex, OBF("OnCloseBindable"));
        lua_getfield(Thread, -1, OBF("Event"));
        lua_setfield(Thread, WrapperIndex, OBF("OnClose"));
        lua_pop(Thread, 1);

        luaL_newmetatable(Thread, OBF("WebSocket"));
        lua_pushvalue(Thread, -1);
        lua_setfield(Thread, -2, OBF("__index"));
        lua_pushstring(Thread, OBF("WebSocket"));
        lua_setfield(Thread, -2, OBF("__type"));
        lua_pop(Thread, 1);
        luaL_getmetatable(Thread, OBF("WebSocket"));
        lua_setmetatable(Thread, WrapperIndex);

        SocketConnection->WrapperRef = lua_ref(Thread, WrapperIndex);
        lua_pop(Thread, 1);

        {
            std::lock_guard<std::mutex> lock(ConnectionsMutex);
            WSConnections[SocketConnection->Id] = SocketConnection;
        }

        return Yielding::Yield(L, [SocketConnection, Url = std::move(Url), Headers = std::move(Headers), Timeout, DisableCertVerification]() -> Yielding::YieldingFunction
                               {
            auto Socket = std::make_shared<ix::WebSocket>();
            {
                std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                if (SocketConnection->ManualCloseRequested || SocketConnection->CloseQueued || SocketConnection->Closed)
                {
                    return [SocketConnection](lua_State *LuaState)
                    {
                        ReleaseConnectionRefs(SocketConnection);
                        lua_pushnil(LuaState);
                        lua_pushstring(LuaState, OBF("websocket is closed"));
                        return 2;
                    };
                }

                SocketConnection->Socket = Socket;
            }
            Socket->disableAutomaticReconnection();
            Socket->setAutoThreadName(false);
            Socket->setHandshakeTimeout(Timeout);
            if (!Headers.empty())
                Socket->setExtraHeaders(Headers);
            if (DisableCertVerification)
            {
                ix::SocketTLSOptions TLSOptions;
                TLSOptions.caFile = "NONE";
                TLSOptions.disable_hostname_validation = true;
                Socket->setTLSOptions(TLSOptions);
            }
            Socket->setUrl(Url);

            std::weak_ptr<Structures::WSConnection> WeakConnection = SocketConnection;
            Socket->setOnMessageCallback([WeakConnection](const ix::WebSocketMessagePtr &Message)
            {
                const auto ConnectionRef = WeakConnection.lock();
                if (!ConnectionRef)
                    return;

                switch (Message->type)
                {
                case ix::WebSocketMessageType::Open:
                {
                    {
                        std::lock_guard<std::mutex> lock(ConnectionRef->Mutex);
                        if (ConnectionRef->State != Structures::ConnectState::Pending)
                            return;

                        ConnectionRef->State = Structures::ConnectState::Open;
                        ConnectionRef->Opened = true;
                        ConnectionRef->Connected = true;
                    }
                    ConnectionRef->Condition.notify_all();
                    break;
                }
                case ix::WebSocketMessageType::Message:
                {
                    bool ShouldQueue = false;
                    {
                        std::lock_guard<std::mutex> lock(ConnectionRef->Mutex);
                        ShouldQueue = ConnectionRef->Opened && ConnectionRef->Connected && !ConnectionRef->CloseQueued && ConnectionRef->WrapperRef != 0;
                    }

                    if (ShouldQueue)
                        QueueMessage(ConnectionRef, std::string(Message->str.data(), Message->str.size()), Message->binary);

                    break;
                }
                case ix::WebSocketMessageType::Close:
                {
                    bool ShouldQueue = false;
                    {
                        std::lock_guard<std::mutex> lock(ConnectionRef->Mutex);
                        ConnectionRef->Closed = true;
                        ConnectionRef->Connected = false;

                        if (!ConnectionRef->Opened)
                        {
                            if (ConnectionRef->State == Structures::ConnectState::Pending)
                            {
                                ConnectionRef->State = Structures::ConnectState::Failed;
                                ConnectionRef->Error = Message->closeInfo.reason.empty() ? "Failed to connect to WebSocket (connection closed or timed out)" : Message->closeInfo.reason;
                            }
                        }
                        else if (!ConnectionRef->CloseQueued)
                        {
                            ConnectionRef->CloseQueued = true;
                            ShouldQueue = ConnectionRef->WrapperRef != 0;
                        }
                    }

                    ConnectionRef->Condition.notify_all();
                    if (!ConnectionRef->Opened)
                    {
                        std::lock_guard<std::mutex> lock(ConnectionsMutex);
                        WSConnections.erase(ConnectionRef->Id);
                    }
                    else if (ShouldQueue)
                    {
                        {
                            std::lock_guard<std::mutex> lock(ConnectionsMutex);
                            WSConnections.erase(ConnectionRef->Id);
                        }
                        QueueClose(ConnectionRef, Message->closeInfo.code, Message->closeInfo.reason);
                    }

                    break;
                }
                case ix::WebSocketMessageType::Error:
                {
                    {
                        std::lock_guard<std::mutex> lock(ConnectionRef->Mutex);
                        if (ConnectionRef->State != Structures::ConnectState::Pending)
                            return;

                        ConnectionRef->State = Structures::ConnectState::Failed;
                        ConnectionRef->Error = Message->errorInfo.reason.empty() ? OBF("Failed to connect to WebSocket (connection closed or timed out)") : Message->errorInfo.reason;
                    }
                    ConnectionRef->Condition.notify_all();
                    break;
                }
                default:
                    break;
                }
            });

            Socket->start();

            std::string ErrorMessage;
            Structures::ConnectState FinalState = Structures::ConnectState::Pending;
            {
                std::unique_lock<std::mutex> lock(SocketConnection->Mutex);
                const bool Signaled = SocketConnection->Condition.wait_for(
                    lock,
                    std::chrono::seconds(Timeout + 1),
                    [&SocketConnection]()
                    {
                        return SocketConnection->State != Structures::ConnectState::Pending;
                    });

                if (!Signaled)
                {
                    SocketConnection->State = Structures::ConnectState::Failed;
                    SocketConnection->Error = OBFUSCATE("Failed to connect to WebSocket (connection closed or timed out)");
                }

                ErrorMessage = SocketConnection->Error;
                FinalState = SocketConnection->State;
            }

            if (FinalState != Structures::ConnectState::Open)
            {
                Socket->stop();
                {
                    std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                    SocketConnection->Socket.reset();
                }

                return [SocketConnection, ErrorMessage = std::move(ErrorMessage)](lua_State *LuaState) mutable
                {
                    {
                        std::lock_guard<std::mutex> lock(ConnectionsMutex);
                        WSConnections.erase(SocketConnection->Id);
                    }
                    ReleaseConnectionRefs(SocketConnection);

                    lua_pushnil(LuaState);
                    lua_pushlstring(LuaState, ErrorMessage.c_str(), ErrorMessage.size());
                    return 2;
                };
            }

            return [SocketConnection](lua_State *LuaState)
            {
                int WrapperRef = 0;
                lua_State *Thread = SocketConnection->OwnerThread;
                {
                    std::lock_guard<std::mutex> lock(SocketConnection->Mutex);
                    WrapperRef = SocketConnection->WrapperRef;
                }

                if (!Thread || WrapperRef == 0)
                {
                    lua_pushnil(LuaState);
                    return 1;
                }

                lua_getref(Thread, WrapperRef);
                if (lua_istable(Thread, -1))
                {
                    lua_pushboolean(Thread, true);
                    lua_setfield(Thread, -2, OBF("Connected"));
                }
                lua_xmove(Thread, LuaState, 1);
                return 1;
            }; });
    }
}

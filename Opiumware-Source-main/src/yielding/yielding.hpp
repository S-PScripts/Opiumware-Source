#pragma once
#include <mutex>
#include <functional>
#include "../decl/decl.hpp"

template <class T>
class YieldHandler
{
private:
	std::queue<T> q;
	mutable std::mutex mtx;

public:
	[[nodiscard]]
	bool empty() const noexcept
	{
		std::lock_guard<std::mutex> lock(mtx);
		return q.empty();
	}

	template <class U>
	void enqueue(U &&Value)
	{
		std::lock_guard<std::mutex> lock(mtx);
		q.emplace(std::forward<U>(Value));
	}

	bool try_dequeue(T &Out)
	{
		std::lock_guard<std::mutex> lock(mtx);
		if (q.empty())
			return false;

		Out = std::move(q.front());
		q.pop();
		return true;
	}

	std::optional<T> dequeue()
	{
		std::lock_guard<std::mutex> lock(mtx);
		if (q.empty())
			return std::nullopt;

		T Val = std::move(q.front());
		q.pop();
		return Val;
	}

	void clear() noexcept
	{
		std::queue<T> Local;
		{
			std::lock_guard<std::mutex> lock(mtx);
			q.swap(Local);
		}
	}
};

namespace Yielding
{
	using YieldingFunction = std::function<int(lua_State *)>;
	YieldHandler<std::function<void()>> YieldMap;

	// int Yield(lua_State* L, std::function<YieldingFunction()> YieldingClosure)
	// {
	// 	lua_pushthread(L);
	// 	int YieldedThreadRef = lua_ref(L, -1);
	// 	lua_pop(L, 1);

	// 	std::thread([=]() mutable {
	// 		auto YieldResult = YieldingClosure();
	// 		int ResultCount = YieldResult(L);

	// 		lua_State* YieldThread = lua_newthread(L);

	// 		lua_getglobal(YieldThread, OBF("task"));
	// 		lua_getfield(YieldThread, -1, OBF("defer"));
	// 		lua_pushthread(L);
	// 		lua_xmove(L, YieldThread, 1);
	// 		lua_pop(L, 1);

	// 		for (int i = ResultCount; i >= 1; --i)
	// 		{
	// 			lua_pushvalue(L, -i);
	// 			lua_xmove(L, YieldThread, 1);
	// 		}

	// 		int status = lua_pcall(YieldThread, ResultCount + 1, 0, 0);
	// 		lua_unref(YieldThread, YieldedThreadRef);
	// 	}).detach();

	// 	return lua_yield(L, 0);
	// }

	// int Yield(lua_State *L, const std::function<YieldingFunction()> &YieldingClosure)
	// {
	// 	if (*(uintptr_t *)(DataModel + Offsets::Workspace) == 0 || lua_mainthread(L) != lua_mainthread(MainThread) || !lua_isyieldable(L))
	// 		return 0;

	// 	luaC_threadbarrier(L);
	// 	lua_pushthread(L);
	// 	int YieldedThreadRef = lua_ref(L, -1);
	// 	lua_pop(L, 1);

	// 	std::thread([L, YieldingClosure, YieldedThreadRef]()
	// 				{
	// 			YieldingFunction ResumeFunc;
	// 			std::string WorkerError;
	// 			try
	// 			{
	// 				ResumeFunc = YieldingClosure();
	// 			}
	// 			catch (const std::exception &ex)
	// 			{
	// 				WorkerError = ex.what();
	// 			}

	// 			YieldMap.enqueue([L, ResumeFunc = std::move(ResumeFunc), WorkerError = std::move(WorkerError), YieldedThreadRef]() mutable {
	// 				if (*(uintptr_t *)(DataModel + Offsets::Workspace) == 0)
	// 				{
	// 					lua_unref(L, YieldedThreadRef);
	// 					return;
	// 				}
	// 				if (!IsValidPointer((void *)L) || !IsValidPointer((void *)L->global))
	// 				{
	// 					lua_unref(L, YieldedThreadRef);
	// 					return;
	// 				}
	// 				if (lua_mainthread(L) != lua_mainthread(MainThread) || !lua_isyieldable(L))
	// 				{
	// 					lua_unref(L, YieldedThreadRef);
	// 					return;
	// 				}

	// 				int status = LUA_OK;
	// 				if (!WorkerError.empty())
	// 				{
	// 					lua_pushlstring(L, WorkerError.c_str(), WorkerError.size());
	// 					status = lua_resumeerror(L, nullptr);
	// 				}
	// 				else
	// 				{
	// 					int Arguments = 0;
	// 					try
	// 					{
	// 						Arguments = ResumeFunc ? ResumeFunc(L) : 0;
	// 					}
	// 					catch (const std::exception &ex)
	// 					{
	// 						std::string ErrorMessage = ex.what();
	// 						lua_pushlstring(L, ErrorMessage.c_str(), ErrorMessage.size());
	// 						status = lua_resumeerror(L, nullptr);
	// 					}

	// 					if (status == LUA_OK)
	// 						status = lua_resume(L, nullptr, Arguments);
	// 				}

	// 				if (status != LUA_OK)
	// 				{
	// 					const char *err = lua_tostring(L, -1);
	// 					Offsets::Print(2, OBF("Exception while yielding: %s"), err ? err : OBF("unknown"));
	// 					lua_settop(L, 0);
	// 				}

	// 				lua_unref(L, YieldedThreadRef);
	// 			}); })
	// 		.detach();

	// 	return lua_yield(L, 0);
	// }

	int Yield(lua_State *L, const std::function<YieldingFunction()> &YieldingClosure)
	{
		const uintptr_t CurrentDataModel = DataModel.load();
		lua_State *CurrentMainThread = MainThread.load();
		if (!CurrentDataModel || *(uintptr_t *)(CurrentDataModel + Offsets::Workspace) == 0 || !CurrentMainThread || lua_mainthread(L) != lua_mainthread(CurrentMainThread) || !lua_isyieldable(L))
			return 0;

		lua_pushthread(L);
		int YieldedThreadRef = lua_ref(L, -1);
		lua_pop(L, 1);

		std::thread([L, YieldingClosure, YieldedThreadRef]()
					{
			const uintptr_t WorkerDataModel = DataModel.load();
			if (!WorkerDataModel || *(uintptr_t *)(WorkerDataModel + Offsets::Workspace) == 0)
				return;
			YieldingFunction ResumeFunc;
			std::string WorkerError;

			try
			{
				ResumeFunc = YieldingClosure();
			}
			catch (const std::exception &Ex)
			{
				WorkerError = Ex.what();
			}

			YieldMap.enqueue([L, ResumeFunc = std::move(ResumeFunc), WorkerError = std::move(WorkerError), YieldedThreadRef]() mutable
			{
				const uintptr_t ResumeDataModel = DataModel.load();
				if (!ResumeDataModel || *(uintptr_t *)(ResumeDataModel + Offsets::Workspace) == 0)
					return;

				if (!IsValidPointer((void *)L) || !IsValidPointer((void *)L->global))
					return;

				lua_State *ResumeMainThread = MainThread.load();
				if (!ResumeMainThread || lua_mainthread(L) != lua_mainthread(ResumeMainThread) || !lua_isyieldable(L))
					return;

				lua_getref(L, YieldedThreadRef);

				int ResultCount = 0;

				if (WorkerError.empty())
				{
					try
					{
						ResultCount = ResumeFunc ? ResumeFunc(L) : 0;
					}
					catch (const std::exception &Ex)
					{
						WorkerError = Ex.what();
					}
				}

				if (!WorkerError.empty())
				{
					lua_pushlstring(L, WorkerError.c_str(), WorkerError.size());
					ResultCount = 1;
				}

				lua_State *YieldThread = lua_newthread(L);
				int YieldThreadRef = lua_ref(L, -1);
				lua_pop(L, 1);

				lua_getglobal(YieldThread, OBF("task"));
				lua_getfield(YieldThread, -1, OBF("defer"));
				lua_remove(YieldThread, -2);
				lua_pushvalue(L, 1);
				lua_xmove(L, YieldThread, 1);

				int start = lua_gettop(L) - ResultCount + 1;
				for (int i = 0; i < ResultCount; ++i) {
					lua_pushvalue(L, start + i);
					lua_xmove(L, YieldThread, 1);
				}

				int Status = lua_pcall(YieldThread, ResultCount + 1, 0, 0);
				if (Status != LUA_OK)
				{
					const char *Err = lua_tostring(YieldThread, -1);
					Offsets::Print(2, OBF("Exception while yielding: %s"), Err ? Err : OBF("unknown"));
					lua_pop(YieldThread, 1);
				}

				lua_settop(YieldThread, 0);
				lua_unref(L, YieldThreadRef);
				lua_unref(L, YieldedThreadRef);
			}); })
			.detach();

		return lua_yield(L, 0);
	}

	void ClearYieldMap()
	{
		YieldMap.clear();
	}
}

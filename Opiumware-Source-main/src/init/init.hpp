#pragma once
const char *Init = OBFUSCATE(R"(
	local Env = getgenv();
	
	local TypeCheck = function(Value, ExpectedType, ArgNum, FuncName)
		local ActualType = typeof(Value)
		if ActualType ~= ExpectedType then
			assert(ActualType == ExpectedType, ('invalid argument #%d to \'%s\' (%s expected, got %s)'):format(ArgNum, FuncName, ExpectedType, ActualType))
		end
	end

	Env.getrunningscripts = newcclosure(function()
		local scripts = getscripts();
		local RunningScripts = {}

		for i, v in getallthreads() do 
			local script = getscriptfromthread(v)      
			if table.find(RunningScripts, script) then continue end
			if table.find(scripts, script) then 
				table.insert(RunningScripts, script)
			end 
			if table.find(RunningScripts, script) then continue end
			table.insert(RunningScripts, script)
		end
		return RunningScripts 
	end)
	
	Env.getsenv = newcclosure(function(inst)
		for i, v in getgc() do
			if typeof(v) == "function" then
				local fenv = getfenv(v);
				if fenv and fenv.script == inst then
					return fenv
				end
			end 
		end
		for i, v in getallthreads() do
			if getscriptfromthread(v) == inst then
				return gettenv(v)
			end
		end
		return nil
	end)

	Env.getscriptenv = getsenv
	Env.getmoduleenv = getsenv
	Env.getmenv = getsenv

	Env.setnetworkowner = newcclosure(function(Part, Bool)
		TypeCheck(Part, 'Instance', 1, 'setnetworkowner')
		if not Part:IsA("BasePart") then
			assert((Script:IsA("Script") and Script.RunContext == Enum.RunContext.Client) or Script:IsA("LocalScript") or Script:IsA("ModuleScript"), 'invalid argument #1 to \'setnetworkowner\' (BasePart expected, got ' .. typeof(part) .. ')', 0)
		end
		TypeCheck(Bool, 'boolean', 2, 'setnetworkowner')
		sethiddenproperty(Part, "NetworkOwnershipRule", Bool and Enum.NetworkOwnership.Automatic or Enum.NetworkOwnership.Manual)
	end)
	
	Env.setsimulationradius = newcclosure(function(Radius, maxRadius)
		TypeCheck(Radius, 'number', 1, 'setsimulationradius')
		sethiddenproperty(game:GetService("Players").LocalPlayer, 'SimulationRadius', Radius)
		sethiddenproperty(game:GetService("Players").LocalPlayer, 'MaxSimulationRadius', maxRadius)
	end)
	
	type Function = ((...any) -> (...any))
	type Table = { [any]: any }
	type ReturnType = Function | Table

	type FunctionFilterOptions = {
		Name: string?, 
		Hash: string?,
		IgnoreExecutor: boolean?,
		Constants: { any }?,
		Upvalues: { any }?,
	}

	type TableFilterOptions = {
		Metatable: { any }?,
		Keys: { any }?,
		Values: { any }?,
		KeyValuePairs: { [any]: any }?,
	}

	local bit_equal = function(a, b)
		if typeof(a) ~= "number" or typeof(b) ~= "number" then
			return rawequal(a, b)
		end

		local a_is_nan = a ~= a
		local b_is_nan = b ~= b
		if a_is_nan and b_is_nan then
			return true
		end

		return string.pack("<d", a) == string.pack("<d", b)
	end

	local bit_find = function(tbl, value)
		for _, v in pairs(tbl) do
			if bit_equal(v, value) then
				return true
			end
		end
		return false
	end

	Env.filtergc = function(filter_type: "function" | "table", filter_options: FunctionFilterOptions | TableFilterOptions, return_one: boolean): ReturnType? | { ReturnType }
		local output = {}
		local lower_type = string.lower(filter_type)

		if lower_type == "function" then
			local info, find, insert = debug.getinfo, table.find, table.insert
			local constants, upvalues = debug.getconstants, debug.getupvalues
			local opt = filter_options :: FunctionFilterOptions

			local name = opt.Name
			local hash = opt.Hash
			local consts = opt.Constants
			local upvals = opt.Upvalues
			local ignore_exec = opt.IgnoreExecutor ~= false

			local no_criteria = not name and not hash and not consts and not upvals

			for _, f in pairs(getgc()) do
				if typeof(f) ~= "function" or iscclosure(f) or (ignore_exec and isexecutorclosure(f)) then continue end

				local i = info(f)
				if no_criteria then
					table.insert(output, f)
				elseif (not name or i.name == name)
					and (not hash or getfunctionhash(f) == hash)
					and (not upvals or (i.nups ~= 0 and (function()
						for _, v in pairs(upvalues(f)) do
							if bit_find(upvals, v) then
								return true
							end
						end
						return false
					end)()))
					and (not consts or (function()
						local c = constants(f)
						if not c then return false end

						for _, needle in pairs(consts) do
							local found = false
							for _, cv in pairs(c) do
								if bit_equal(cv, needle) then
									found = true
									break
								end
							end
							if not found then
								return false
							end
						end
						return true
					end)())
				then
					table.insert(output, f)
					if return_one then break end
				end
			end
			return return_one and output[1] or output

		elseif lower_type == "table" then
			local find, insert = table.find, table.insert
			local opt = filter_options :: TableFilterOptions

			local keys, values, kv, meta = opt.Keys, opt.Values, opt.KeyValuePairs, opt.Metatable
			local no_criteria = not keys and not values and not kv and not meta

			local function check(tbl: Table, depth: number): boolean
				if depth > 1 then return false end

				if no_criteria then return true end

				for k, v in pairs(tbl) do
					if (keys and bit_find(keys, k))
						or (values and bit_find(values, v))
						or (kv and bit_equal(kv[k], v))
					then
						return true
					end

					if typeof(v) == "table" and check(v, depth + 1) then return true end
				end

				return meta and getrawmetatable(tbl) == meta
			end

			for _, t in pairs(getgc(true)) do
				if typeof(t) == "table"
					and t ~= keys
					and t ~= values
					and t ~= kv
					and check(t, 1)
				then
					insert(output, t)
					if return_one then break end
				end
			end

			return return_one and output[1] or output
		end
	end
)");

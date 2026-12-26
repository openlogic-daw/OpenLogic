ardour {
	["type"]    = "dsp",
	name        = "Scripter",
	category    = "Utility",
	license     = "GPLv2",
	author      = "OpenLogic",
	description = [[A MIDI effect that you write. HandleMIDI gets each message and sends what it wants; ProcessMIDI runs in each cycle, for what has to happen with the time of the song.

To make your own: copy this file to the folder "scripts" of your settings with another name, change the "name" above, and write in the part that says YOUR SCRIPT.]]
}

function dsp_ioconfig ()
	return { { midi_in = 1, midi_out = 1, audio_in = 0, audio_out = 0}, }
end

function dsp_options ()
	return { time_info = true, regular_block_length = true }
end

--[[ ------------------------------ YOUR SCRIPT ------------------------------

An event has: type ("note on", "note off", "poly pressure", "control change",
"program change", "channel pressure", "pitch bend"), channel (1 to 16), and
  pitch, velocity  of a note
  number, value    of a controller, and value of the others (pitch bend: -8192
                   to 8191)

  event:send ()                      now
  event:sendAfterMilliseconds (ms)
  event:sendAfterBeats (beats)
  event:copy ()                      another one, equal
  event:trace ()                     writes it in the log: only to try things,
                                     it is not safe while you record
  Event ("note on", { pitch = 60, velocity = 100 })   a new one

GetParameter ("name") is the value of a control of the list below, and
GetTimingInfo () tells playing, tempo, beat. ]]

PluginParameters = {
	-- { name = "Transpose", min = -24, max = 24, default = 0, integer = true },
}

function HandleMIDI (event)
	event:send ()
end

function ProcessMIDI ()
end

-- ---------------------------------------------------------------------------

local kinds = {
	[0x80] = "note off", [0x90] = "note on", [0xa0] = "poly pressure", [0xb0] = "control change",
	[0xc0] = "program change", [0xd0] = "channel pressure", [0xe0] = "pitch bend"
}
local codes = {}
for code, name in pairs (kinds) do
	codes[name] = code
end

local rate    = 48000
local now     = 0  -- samples since the start, at the beginning of the cycle
local offset  = 0  -- of the message that is being handled
local length  = 0  -- of the cycle
local queue   = {} -- what is to be sent: { at = sample, data = bytes }
local count   = 0  -- of all that has been sent, to keep the order

function dsp_init (r)
	rate = r
end

function dsp_params ()
	local list = {}
	for i, p in ipairs (PluginParameters) do
		list[i] = { ["type"] = "input", name = p.name, min = p.min or 0, max = p.max or 1, default = p.default or 0, integer = p.integer, toggled = p.toggled, enum = p.enum, scalepoints = p.scalepoints }
	end
	return list
end

local function whole (v, low, high)
	v = math.floor ((tonumber (v) or 0) + 0.5)
	return math.max (low, math.min (high, v))
end

local class = {}
class.__index = class

function Event (type, values)
	local e = setmetatable ({ type = type, channel = 1 }, class)
	for k, v in pairs (values or {}) do
		e[k] = v
	end
	return e
end

local function read (d)
	local code = d[1] - d[1] % 16
	local e    = Event (kinds[code], { channel = d[1] % 16 + 1 })
	if code == 0x90 and d[3] == 0 then
		e.type = "note off"
	end
	if code <= 0x90 then
		e.pitch    = d[2]
		e.velocity = d[3]
	elseif code == 0xa0 then
		e.pitch = d[2]
		e.value = d[3]
	elseif code == 0xb0 then
		e.number = d[2]
		e.value  = d[3]
	elseif code == 0xe0 then
		e.value = d[2] + 128 * d[3] - 8192
	else
		e.value = d[2]
	end
	return e
end

local function bytes (e)
	local code = codes[e.type]
	if not code then
		return nil
	end
	local status = code + whole (e.channel, 1, 16) - 1
	if code == 0x90 then
		return { status, whole (e.pitch, 0, 127), whole (e.velocity or 100, 1, 127) }
	elseif code == 0x80 then
		return { status, whole (e.pitch, 0, 127), whole (e.velocity or 64, 0, 127) }
	elseif code == 0xa0 then
		return { status, whole (e.pitch, 0, 127), whole (e.value, 0, 127) }
	elseif code == 0xb0 then
		return { status, whole (e.number, 0, 127), whole (e.value, 0, 127) }
	elseif code == 0xe0 then
		local v = whole (e.value, -8192, 8191) + 8192
		return { status, v % 128, v // 128 }
	end
	return { status, whole (e.value, 0, 127) }
end

local function put (samples, data)
	if data then
		count = count + 1
		queue[#queue + 1] = { at = now + offset + math.max (0, math.floor (samples + 0.5)), order = count, data = data }
	end
end

local function tempo ()
	return time and time.tempo or 120
end

function class:send ()
	put (0, bytes (self))
end

function class:sendAfterMilliseconds (ms)
	put (ms * rate / 1000, bytes (self))
end

function class:sendAfterBeats (beats)
	put (beats * 60 / tempo () * rate, bytes (self))
end

function class:copy ()
	return Event (self.type, self)
end

function class:trace ()
	print (self.type, "channel " .. self.channel, self.pitch or self.number or "", self.velocity or self.value or "")
end

function GetParameter (name)
	local values = CtrlPorts:array ()
	for i, p in ipairs (PluginParameters) do
		if p.name == name then
			return values[i]
		end
	end
	return nil
end

function GetTimingInfo ()
	return { playing = time ~= nil and time.sample_end ~= time.sample, tempo = tempo (), beat = time and time.beat or 0, samples = length }
end

local function before (a, b)
	return a.at < b.at or (a.at == b.at and a.order < b.order)
end

function dsp_run (_, _, n_samples)
	assert (type (midiout) == "table")
	length = n_samples

	-- there may be holes in the list
	local heard = {}
	for k, m in pairs (midiin) do
		heard[#heard + 1] = { order = k, at = m["time"], data = m["data"] }
	end
	table.sort (heard, before)
	for _, m in ipairs (heard) do
		local d = m.data
		offset  = m.at - 1
		if #d > 0 and #d <= 3 and d[1] >= 0x80 and d[1] < 0xf0 then
			HandleMIDI (read (d))
		else
			put (0, d) -- what is not for a channel goes on as it is
		end
	end
	offset = 0
	ProcessMIDI ()

	-- what has to go out in this cycle, in order; the rest waits
	local later, ready = {}, {}
	for _, q in ipairs (queue) do
		if q.at < now + n_samples then
			ready[#ready + 1] = q
		else
			later[#later + 1] = q
		end
	end
	table.sort (ready, before)
	local begun = {}
	for _, q in ipairs (ready) do
		local d, at = q.data, math.max (1, q.at - now + 1)
		local key   = d[1] % 16 * 128 + (d[2] or 0)
		if d[1] >= 0x90 and d[1] < 0xa0 then
			begun[key] = at
		elseif d[1] >= 0x80 and d[1] < 0x90 and begun[key] == at then
			-- the host would put this end before its beginning
			at = at + 1
		end
		if at > n_samples then
			later[#later + 1] = q
		else
			midiout[#midiout + 1] = { time = at, data = d }
		end
	end
	queue = later
	now   = now + n_samples
end

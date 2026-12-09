#pragma once
namespace EmbeddedLuaCode
{
    constexpr auto SetEventHandlerGlobals = R"~LUA~(
local pcall, error = pcall, error
function SetEventHandlerGlobals(handlerfn, _source, _this, _sourceResource, _sourceResourceRoot, _eventName, ...)
    local oldSource, oldThis, oldSourceResource, oldSourceResourceRoot, oldEventName = source, this, sourceResource, sourceResourceRoot, eventName
    source, this, sourceResource, sourceResourceRoot, eventName = _source, _this, _sourceResource, _sourceResourceRoot, _eventName
    local ok, err = pcall(handlerfn, ...)
    source, this, sourceResource, sourceResourceRoot, eventName = oldSource, oldThis, oldSourceResource, oldSourceResourceRoot, oldEventName
    if not ok then
        error(err, 0)
    end
end
    )~LUA~";
};

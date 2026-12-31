-- A value made from others, made again only when one of them is another one. A list has to stay the same table as long
-- as nothing in it changes: its ListView would build its rows anew.

--- `inputs()` returns what the value depends on; `make(...)` gets that and returns the value.
return function(inputs, make)
    local last, value
    return function()
        local now = table.pack(inputs())
        local same = last ~= nil and last.n == now.n
        for i = 1, now.n do same = same and rawequal(last[i], now[i]) end
        if not same then last, value = now, make(table.unpack(now, 1, now.n)) end
        return value
    end
end

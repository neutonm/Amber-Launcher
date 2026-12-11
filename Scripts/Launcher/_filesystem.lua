-- FILE:        _filesystem.lua
-- DESCRIPTION: Cross-platform filesystem and IO helpers

local fs = {}

fs.OS_NAME           = fs.OS_NAME or (OS_NAME and OS_NAME or "Windows")
fs.OS_FILE_SEPARATOR = OS_FILE_SEPARATOR

-------------------------------------------------------------------------------
-- Static Helper Functions (replaced shell calls with Lua/lfs)
-------------------------------------------------------------------------------

local lfs = lfs  -- lfs is already available globally

-------------------------------------------------------------------------------
-- Path functions
-------------------------------------------------------------------------------
function fs.PathGetDirectory(full)
    return full:match("^(.*)[/\\][^/\\]+$") or ""
end

function fs.PathJoin(...)
    return table.concat({...}, fs.OS_FILE_SEPARATOR)
end

function fs.PathSplit(fp)
    local dir = fp:match("^(.*)"..fs.OS_FILE_SEPARATOR)
    local file = fp:match("[^"..fs.OS_FILE_SEPARATOR.."]+$")
    return dir or "", file
end

function fs.PathResolveCaseInsensitive(base_dir, relative_path)
    if not relative_path or relative_path == "" then
        return false
    end

    local comps, current = {}, base_dir
    for part in relative_path:gmatch("[^/\\]+") do
        comps[#comps+1] = part
    end

    for i = 1, #comps - 1 do
        local act = fs.DirectoryFindCaseInsensitive(current, comps[i])
        if not act then
            return false
        end
        current = fs.PathJoin(current, act)
    end

    local actFile = fs.DirectoryFindCaseInsensitive(current, comps[#comps])
    return actFile and fs.PathJoin(current, actFile) or false
end

-- Recursive delete (file or directory)
function fs.PathDelete(path)
    local attr = lfs.attributes(path)
    if not attr then return false end

    if attr.mode == "file" then
        return os.remove(path)
    elseif attr.mode == "directory" then
        for entry in lfs.dir(path) do
            if entry ~= "." and entry ~= ".." then
                local sub = fs.PathJoin(path, entry)
                fs.PathDelete(sub)
            end
        end
        return lfs.rmdir(path)
    end
    return false
end

function fs.PathNormalize(path)
    if fs.OS_NAME == "Windows" then
        return (path:gsub("/", "\\"))
    else
        return path
    end
end

function fs.PathClean(path)
    local sep  = fs.OS_FILE_SEPARATOR
    local parts = {}
    for part in path:gmatch("[^"..sep.."]+") do
        if part == ".." then
            table.remove(parts)
        elseif part ~= "." then
            table.insert(parts, part)
        end
    end
    local root = path:sub(1,1) == sep and sep or ""
    return root .. table.concat(parts, sep)
end

-------------------------------------------------------------------------------
-- Directory functions
-------------------------------------------------------------------------------

function fs.CurrentDir()
    return lfs.currentdir() or ""
end

function fs.DirectoryList(dir)
    local listing = {}
    local target = (dir == "" or dir == nil) and "." or dir
    for entry in lfs.dir(target) do
        if entry ~= "." and entry ~= ".." then
            listing[#listing+1] = entry
        end
    end
    return listing
end

function fs.DirectoryFindCaseInsensitive(dir, name)
    if lfs.attributes(dir, "mode") ~= "directory" then
        return nil
    end

    for _, file in ipairs(fs.DirectoryList(dir)) do
        if file:lower() == name:lower() then
            return file
        end
    end
    return nil
end

-- Recursively create directories
function fs.DirectoryEnsure(path)
    if path == "" or path == nil then return end
    local sep = fs.OS_FILE_SEPARATOR
    local prefix = ""

    -- Preserve absolute roots, including Windows drives and network shares.
    if fs.OS_NAME == "Windows" and path:match("^%a:[/\\]") then
        prefix = path:sub(1,2)
        path = path:sub(3)
    elseif fs.OS_NAME == "Windows" and path:match("^[/\\][/\\]") then
        prefix = path:match("^[/\\][/\\][^/\\]+[/\\][^/\\]+") or ""
        path   = path:sub(#prefix + 1)
    elseif path:sub(1, 1) == sep then
        prefix = sep
        path   = path:sub(2)
    end

    local current = prefix
    for part in path:gmatch("[^"..sep.."]+") do
        current = current == "" and part or current:gsub("[/\\]+$", "")..sep..part
        local ok, err = lfs.mkdir(current)
        if not ok and lfs.attributes(current, "mode") ~= "directory" then
            return false, err
        end
    end
    return true
end

-------------------------------------------------------------------------------
-- File operations
-------------------------------------------------------------------------------

function fs.FilesList(dir)
    local files = {}
    local target = (dir == "" or dir == nil) and "." or dir
    for entry in lfs.dir(target) do
        if entry ~= "." and entry ~= ".." then
            local full = fs.PathJoin(target, entry)
            local attr = lfs.attributes(full)
            if attr and attr.mode == "file" then
                files[#files+1] = entry
            end
        end
    end
    return files
end

function fs.FilesCheck(dst, fileList)
    local missing = {}
    for _, rel in ipairs(fileList) do
        if not fs.PathResolveCaseInsensitive(dst, rel) then
            missing[#missing+1] = rel
        end
    end
    if #missing == 0 then
        return true
    end
    AL_print("[Game] Failure: The following files are missing in "..dst..":")
    for _,f in ipairs(missing) do
        AL_print("[Game] - "..f)
    end
    return false
end

function fs.FileCopy(srcRoot, dstRoot, rel, progress)
    local src = fs.PathResolveCaseInsensitive(srcRoot, rel)
    if not src then
        AL_print("[Game] Error: Source file not found: "..rel)
        return false
    end
    local dest       = fs.PathResolveCaseInsensitive(dstRoot, rel) or
        fs.PathJoin(dstRoot, src:sub(#srcRoot + 2))
    local destDir, _ = fs.PathSplit(dest)

    if not fs.DirectoryEnsure(destDir) then return false end

    local r = io.open(src,  "rb"); if not r then return false end
    local w = io.open(dest, "wb"); if not w then r:close(); return false end

    local success = true
    local copied, reported = 0, 0
    local size = progress and lfs.attributes(src, "size") or 0
    while true do
        local chunk, err = r:read(65536)
        if not chunk then
            success = err == nil
            break
        end
        if not w:write(chunk) then
            success = false
            break
        end
        if progress then
            copied = copied + #chunk
            if copied - reported >= 1048576 then
                progress(copied, size)
                reported = copied
            end
        end
    end
    local readClosed  = r:close()
    local writeClosed = w:close()
    if not success or not readClosed or not writeClosed then
        os.remove(dest)
        return false
    end
    if progress then progress(size, size) end
    AL_print("[Game] Copied: "..rel)
    return true
end

function fs.FilesCopy(srcRoot, dstRoot, list)
    for _, rel in ipairs(list) do
        fs.FileCopy(srcRoot, dstRoot, rel)
    end
    AL_print("[Game] File copying completed.")
end

-- Move contents of one directory into another (includes hidden files)
function fs.FilesMove(src_dir, dst_dir)
    fs.DirectoryEnsure(dst_dir)
    for entry in lfs.dir(src_dir) do
        if entry ~= "." and entry ~= ".." then
            local from = fs.PathJoin(src_dir, entry)
            local to   = fs.PathJoin(dst_dir, entry)
            local ok, err = os.rename(from, to)
            if not ok then
                io.stderr:write("Move failed: "..tostring(err).."\n")
                return false
            end
        end
    end
    return true
end

-------------------------------------------------------------------------------
-- Checks
-------------------------------------------------------------------------------

function fs.IsFileExecutable(path)
    local attr = lfs.attributes(path)
    if not attr or attr.mode ~= "file" then return false end

    if fs.OS_NAME == "Windows" then
        return true  -- executability checks are not straightforward on Windows
    else
        return attr.permissions:match("x") ~= nil
    end
end

function fs.IsFilePresent(path)
    local attr = lfs.attributes(path)
    return attr ~= nil
end

-------------------------------------------------------------------------------
-- Misc
-------------------------------------------------------------------------------

-- On Windows, generates a .lnk shortcut; on Linux, a .desktop file.
function fs.CreateDesktopLink(name, target, icon, arguments)
    assert(type(name)   == "string" and name  ~= "",  "name required")
    assert(type(target) == "string" and target ~= "", "target required")

    icon      = icon or target
    arguments = arguments or ""
    if fs.OS_NAME == "Windows" then
        local temporary = os.tmpname()
        local script    = fs.PathJoin(os.getenv("TEMP") or os.getenv("TMP") or fs.PathGetDirectory(target),
            temporary:match("[^/\\]+$")..".ps1")
        os.remove(temporary)
        local f = io.open(script, "w")
        if not f then return false end
        f:write("\239\187\191$ErrorActionPreference = 'Stop'\n")
        f:write("$shell = New-Object -ComObject WScript.Shell\n")
        f:write("$link = $shell.CreateShortcut([IO.Path]::Combine($shell.SpecialFolders.Item('Desktop'), '",
            name:gsub("'", "''"), ".lnk'))\n")
        f:write("$link.TargetPath = '", target:gsub("'", "''"), "'\n")
        f:write("$link.Arguments = '", arguments:gsub("'", "''"), "'\n")
        f:write("$link.WorkingDirectory = '", fs.PathGetDirectory(target):gsub("'", "''"), "'\n")
        f:write("$link.IconLocation = '", icon:gsub("'", "''"), "'\n$link.Save()\n")
        f:close()
        local result = os.execute('powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "'..script..'"')
        os.remove(script)
        return result == true or result == 0
    elseif fs.OS_NAME == "Linux" then
        local desktop = os.getenv("HOME") .. "/Desktop"
        fs.DirectoryEnsure(desktop)
        local file = fs.PathJoin(desktop, name .. ".desktop")
        local f = io.open(file, "w")
        if not f then return false end
        f:write("[Desktop Entry]\n")
        f:write("Type=Application\n")
        f:write("Name=", name, "\n")
        f:write("Exec=\"", target, "\" ", arguments, "\n")
        f:write("Path=", fs.PathGetDirectory(target), "\n")
        f:write("Icon=", icon, "\n")
        f:write("Terminal=false\n")
        f:write("Categories=Game;\n")
        f:close()
        local result = os.execute("chmod +x '"..file:gsub("'", "'\\''").."'")
        return result == true or result == 0
    end

    io.stderr:write("CreateDesktopLink: Unsupported OS: "..tostring(fs.OS_NAME).."\n")
    return false
end

return fs

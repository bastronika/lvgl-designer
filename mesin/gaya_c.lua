-- Pembantu untuk logika bergaya C; dimuat sekali bila ada berkas .c. salah() dari logika.c.
local C, salah, JENIS = { ada = {} }, ..., {}
-- Disimpan di sini: pengguna boleh memakai nama yang sama untuk variabelnya.
local math, string, table, type, ipairs, pairs, tostring, tonumber, rawget, rawset, setmetatable, getmetatable, catat =
  math, string, table, type, ipairs, pairs, tostring, tonumber, rawget, rawset, setmetatable, getmetatable, catat
local mt = math.type
local I, S, V, R
function C.T(v) return v ~= nil and v ~= false and v ~= 0 end
local function N(v) if v == true then return 1 elseif v == false then return 0 end return v end
C.N = N
local function angka(v)
  v = N(v)
  if type(v) == 'number' then return v end
  salah(v == nil and 'nilainya belum ada' or type(v) == 'string' and "'" .. v .. "' adalah teks, bukan angka; pakai .toInt() atau .toFloat()" or 'bukan angka')
end
function I(v)
  if mt(v) == 'integer' then return v end
  v = angka(v)
  if v ~= v or v >= 2^63 or v < -2^63 then salah('angka terlalu besar untuk bilangan bulat') end
  return math.tointeger(v >= 0 and math.floor(v) or math.ceil(v))
end
C.I = I
function C.F(v) return angka(v) + 0.0 end
function S(v, d)
  if type(v) == 'string' then return v end
  if v == nil then return '' end
  v = N(v)
  if type(v) ~= 'number' then salah('nilai ini tidak bisa dijadikan teks') end
  if d then return string.format('%.' .. I(d) .. 'f', v) end
  return v == math.floor(v) and math.abs(v) < 1e15 and string.format('%d', v) or string.format('%.7g', v)
end
C.S = S
function C.h(v) return string.char(I(v) & 255) end
local function K(v, b)
  v = I(v)
  local n = b < 0 and -b or b
  v = v & (1 << n) - 1
  if b < 0 and v >= 1 << n - 1 then v = v - (1 << n) end
  return v
end
C.K = K
function C.P(a, b)
  if type(a) == 'string' or type(b) == 'string' then return S(a) .. S(b) end
  return angka(a) + angka(b)
end
local function D(a, b)
  if b == 0 then salah('pembagian dengan nol') end
  local q = a // b
  if q < 0 and q * b ~= a then q = q + 1 end
  return q
end
C.D = D
function C.B(a, b) a, b = angka(a), angka(b) if mt(a) == 'integer' and mt(b) == 'integer' then return D(a, b) end return a / b end
function C.M(a, b) a, b = I(a), I(b) if b == 0 then salah('sisa bagi dengan nol') end return math.fmod(a, b) end
function C.H(a, b) a, b = I(a), I(b) if b < 0 or b > 62 then salah('geser bit di luar 0..62') end return a // (1 << b) end
local function periksa(a, i)
  if type(a) ~= 'table' then salah(a == nil and 'larik ini belum ada' or 'ini bukan larik') end
  if mt(i) ~= 'integer' then salah('nomor larik harus bilangan bulat') end
  local n = rawget(a, '_n')
  if n and (i < 0 or i >= n) then salah(n == 0 and 'larik kosong' or string.format('nomor %d di luar larik, yang ada 0 sampai %d', i, n - 1)) end
end
local function X(s, i)
  i = I(i)
  if i < 0 or i > #s then salah(string.format('huruf nomor %d di luar teks sepanjang %d', i, #s)) end
  return s:byte(i + 1) or 0
end
C.X = X
function C.G(a, i) if type(a) == 'string' then return X(a, i) end periksa(a, i) return a[i] end
function C.W(a, i, v) periksa(a, i) a[i] = v return v end
function C.Z(s, i, v) X(s, i) return s:sub(1, i) .. string.char(I(v) & 255) .. s:sub(i + 2) end
function C.O(_, v) return v end
function C.J(a, k)
  if type(a) ~= 'table' then salah("mengambil '." .. k .. "' dari sesuatu yang bukan struct") end
  return a[k]
end

---------------------------------------------------------------- jenis, larik, struct
local BIT = { i8 = -8, u8 = 8, i16 = -16, u16 = 16, u32 = 32 }
local BESAR = { i = 4, i64 = 8, i8 = 1, u8 = 1, i16 = 2, u16 = 2, u32 = 4, f = 4, b = 1, s = 4, ['*'] = 4, ['?'] = 4 }
local function besar(d)
  if BESAR[d] then return BESAR[d] end
  local j = JENIS[d:sub(2)]
  if not j then salah("jenis '" .. d:sub(2) .. "' belum dibuat") end
  if type(j) == 'string' then return besar(j) end
  local n = 0
  for _, f in ipairs(j) do local k = besar(f[2]) for _, x in ipairs(f[3]) do k = k * x end n = n + k end
  return n
end
C.besar = besar
function C.total(v)
  if type(v) == 'table' then
    local n, m = rawget(v, '_n'), getmetatable(v)
    if n then return n == 0 and 0 or type(v[0]) == 'table' and n * C.total(v[0]) or n * besar(rawget(v, '_d') or '?') end
    if m and m.nama then return besar('=' .. m.nama) end
  end
  return 4
end
local function struct(nama, j, v)
  local t, m = {}, v ~= nil and getmetatable(v)
  if v ~= nil and type(v) ~= 'table' or m and m.nama ~= nama then salah('nilai ini bukan struct ' .. nama) end
  local urut = v and not m and rawget(v, '_n')
  if urut and urut > #j then salah('isi struct ' .. nama .. ' lebih banyak dari anggotanya') end
  if v and not m and not urut then for k in pairs(v) do if not j.ada[k] then salah('struct ' .. nama .. " tidak punya '" .. k .. "'") end end end
  for i, f in ipairs(j) do
    local x
    if v then if urut then x = v[i - 1] else x = v[f[1]] end end
    if #f[3] > 0 then t[f[1]] = R(f[3], f[2], x) else t[f[1]] = V(f[2], x) end
  end
  return setmetatable(t, j.meta)
end
function V(d, v)
  if d == '?' or d == '*' then return v end
  if d == 'i' or d == 'i64' then return v == nil and 0 or I(v) end
  if d == 'f' then return v == nil and 0.0 or C.F(v) end
  if d == 'b' then return C.T(v) end
  if d == 's' then return S(v) end
  if BIT[d] then return v == nil and 0 or K(v, BIT[d]) end
  local n = d:sub(2)
  local j = JENIS[n]
  if not j then salah("jenis '" .. n .. "' belum dibuat") end
  if type(j) == 'string' then return V(j, v) end
  return struct(n, j, v)
end
C.V = V
function R(dim, d, v, l)
  l = l or 1
  if v ~= nil and (type(v) ~= 'table' or not rawget(v, '_n')) then salah('isi larik harus ditulis dalam { }') end
  local n = dim[l]
  if n == 0 then n = v and v._n or 0 end
  if n < 0 or n > 100000 then salah('ukuran larik tidak masuk akal') end
  if v and v._n > n then salah(string.format('isi larik %d, ukurannya hanya %d', v._n, n)) end
  local t = { _n = n, _d = d }
  for i = 0, n - 1 do
    local x
    if v then x = v[i] end
    if l < #dim then t[i] = R(dim, d, x, l + 1) else t[i] = V(d, x) end
  end
  return t
end
C.R = R
function C.struct(nama, j)
  j.ada = {}
  for _, f in ipairs(j) do j.ada[f[1]] = true end
  local function tak(_, k) if not j.ada[k] then salah('struct ' .. nama .. " tidak punya '" .. tostring(k) .. "'") end end
  j.meta = { nama = nama, __index = tak, __newindex = function(t, k, v) tak(t, k) rawset(t, k, v) end }
  JENIS[nama] = j
end
function C.alias(nama, d) JENIS[nama] = d end
function C.tiap(a)
  if type(a) ~= 'table' or not a._n then salah('for ( : ) butuh larik') end
  local i = -1
  return function() i = i + 1 if i < a._n then return i, a[i] end end
end

---------------------------------------------------------------- fungsi siap pakai
function C.panjang(a) if type(a) == 'string' then return #a end if type(a) == 'table' and a._n then return a._n end salah('panjang() butuh larik atau teks') end
function C.format(f, ...)
  local a, k = table.pack(...), 0
  return (S(f):gsub('%%([-+ #0]*)(%d*)(%.?%d*)[hlLzjt]*(.)', function(p, w, d, j)
    if j == '%' then return '%' end
    k = k + 1
    if k > a.n then salah('format: isian ke-' .. k .. ' tidak ada') end
    local v, pola = a[k], '%' .. p .. w .. d
    if j == 'd' or j == 'i' then return string.format(pola .. 'd', I(v))
    elseif j == 'u' then v = I(v) return string.format(pola .. 'd', v < 0 and v & 0xFFFFFFFF or v)
    elseif j == 'x' or j == 'X' or j == 'o' then return string.format(pola .. j, I(v) & (I(v) < 0 and 0xFFFFFFFF or -1))
    elseif j == 'c' then return string.char(I(v) & 255)
    elseif j == 'f' or j == 'F' or j == 'e' or j == 'g' then return string.format(pola .. j:lower(), angka(v))
    elseif j == 's' then return string.format(pola .. 's', S(v)) end
    salah("format: '%" .. j .. "' tidak dikenal")
  end))
end
function C.printf(...) local t = C.format(...):gsub('\n$', '') catat(t) end
function C.kosong() end
function C.byte(p, d, n)
  if type(d) == 'table' and d._n then
    local t, m = {}, n and I(n) or d._n
    if m < 0 or m > d._n then salah('serial_kirim: panjangnya melebihi larik') end
    for i = 0, m - 1 do t[i + 1] = string.char(I(d[i]) & 255) end
    return p, table.concat(t)
  end
  return p, n and S(d):sub(1, I(n)) or S(d)
end
function C.abs(v) v = angka(v) return v < 0 and -v or v end
function C.min(a, b) a, b = angka(a), angka(b) return b < a and b or a end
function C.max(a, b) a, b = angka(a), angka(b) return b > a and b or a end
function C.constrain(v, a, b) return C.max(a, C.min(b, v)) end
function C.map(v, a, b, c, d) v, a, b, c, d = I(v), I(a), I(b), I(c), I(d) return D((v - a) * (d - c), b - a) + c end
function C.random(a, b) if b == nil then a, b = 0, a end a, b = I(a), I(b) if b <= a then return a end return math.random(a, b - 1) end
function C.round(v) v = angka(v) return I(v < 0 and v - 0.5 or v + 0.5) end
function C.floor(v) return math.floor(angka(v)) + 0.0 end
function C.ceil(v) return math.ceil(angka(v)) + 0.0 end
function C.pow(a, b) return angka(a) ^ angka(b) end
for _, n in ipairs({ 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'sqrt', 'exp', 'log', 'fmod' }) do
  local f = math[n]
  C[n] = function(a, b) if b ~= nil then return f(angka(a) + 0.0, angka(b) + 0.0) end return f(angka(a) + 0.0) + 0.0 end
end
function C.atan2(a, b) return math.atan(angka(a), angka(b)) end
function C.strlen(s) return #S(s) end
function C.strcmp(a, b) a, b = S(a), S(b) return a == b and 0 or a < b and -1 or 1 end
local function awalan(s, p) return tonumber((S(s):match(p))) or 0 end
function C.atoi(s) return I(awalan(s, '^%s*([-+]?%d+)')) end
function C.atof(s) return awalan(s, '^%s*([-+]?%d*%.?%d*)') + 0.0 end
local CARA = {
  length = function(s) return #s end, isEmpty = function(s) return s == '' end, c_str = function(s) return s end,
  toInt = C.atoi, toFloat = C.atof, charAt = X,
  substring = function(s, a, b) return s:sub(I(a) + 1, b and I(b) or -1) end,
  indexOf = function(s, c, a) if type(c) == 'number' then c = string.char(c & 255) end return (s:find(c, a and I(a) + 1 or 1, true) or 0) - 1 end,
  startsWith = function(s, a) return s:sub(1, #a) == a end, endsWith = function(s, a) return a == '' or s:sub(-#a) == a end,
  equals = function(s, a) return s == a end,
}
function C.Q(s, n, ...)
  if type(s) == 'table' then local f = s[n] if f then return f(...) end end
  if type(s) ~= 'string' then salah('.' .. n .. '() hanya untuk String') end
  return CARA[n](s, ...)
end
_C = C

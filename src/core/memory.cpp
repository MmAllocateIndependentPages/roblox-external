// memory reading (external, uses readprocessmemory)
#include "memory.h"
#include "types.h"

// find process by name (snapshots all running processes)
uint32_t canada_t::find_process_id(const std::string& process_name) {
    uint32_t pid = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(PROCESSENTRY32);
        if (Process32First(snapshot, &pe)) {
            do {
                if (process_name == pe.szExeFile) {
                    pid = pe.th32ProcessID;
                    break;
                }
            } while (Process32Next(snapshot, &pe));
        }
        CloseHandle(snapshot);
    }
    return pid;
}

// find module base address (where the exe is loaded in memory)
uint64_t canada_t::find_module_address(const std::string& module_name) {
    uint64_t addr = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, process_id);
    if (snapshot != INVALID_HANDLE_VALUE) {
        MODULEENTRY32 me;
        me.dwSize = sizeof(MODULEENTRY32);
        if (Module32First(snapshot, &me)) {
            do {
                if (module_name == me.szModule) {
                    addr = reinterpret_cast<uint64_t>(me.modBaseAddr);
                    break;
                }
            } while (Module32Next(snapshot, &me));
        }
        CloseHandle(snapshot);
    }
    return addr;
}

// attach (open process handle for reading memory)
void canada_t::attach_to_process(const std::string& process_name) {
    process_id = find_process_id(process_name);
    process_handle = OpenProcess(PROCESS_ALL_ACCESS, FALSE, process_id);
    module_address = find_module_address(process_name);
}

// read roblox string (sso: short strings stored inline, long strings stored on heap)
std::string canada_t::read_string(uint64_t address) {
    // string length is at a fixed offset
    int32_t length = read<int32_t>(address + Offsets::Misc::StringLength);
    // if length >= 16, the string is on the heap (follow pointer at +0x0)
    // if length < 16, the string is stored inline starting at the address
    uint64_t str_addr = (length >= 16) ? read<uint64_t>(address) : address;
    if (length <= 0 || length > 255) return "";
    std::vector<char> buf(length + 1, 0);
    ReadProcessMemory(process_handle, reinterpret_cast<void*>(str_addr), buf.data(), length, nullptr);
    return std::string(buf.data());
}

// --- roblox instance class ---

// read instance name (uses namecontainer offset, which points to the name string)
std::string rbx::instance_t::get_name() const {
    uint64_t container = Offsets::Instance::NameContainer;
    if (container == 0) container = Offsets::Instance::Name;
    uint64_t ptr = canada->read<uint64_t>(address + container);
    if (ptr != 0) return canada->read_string(ptr);
    return "unknown";
}

// read class name (instance -> classdescriptor -> classname, also an sso string)
std::string rbx::instance_t::get_class_name() const {
    uint64_t classAddr = canada->read<uint64_t>(address + Offsets::Instance::ClassDescriptor);
    uint64_t nameAddr = canada->read<uint64_t>(classAddr + Offsets::Instance::ClassName);
    return canada->read_string(nameAddr);
}

// read character model (player -> modelinstance pointer)
rbx::instance_t rbx::instance_t::get_model_instance() const {
    return rbx::instance_t(canada->read<uint64_t>(address + Offsets::Player::ModelInstance));
}

// read team
uint64_t rbx::instance_t::get_team() const {
    return canada->read<uint64_t>(address + Offsets::Player::Team);
}

// read children (array of instance pointers, stride 0x10 = 16 bytes per entry)
std::vector<rbx::instance_t> rbx::instance_t::get_children() const {
    std::vector<instance_t> children;
    uint64_t start = canada->read<uint64_t>(address + Offsets::Instance::ChildrenStart);
    uint64_t end = canada->read<uint64_t>(start + Offsets::Instance::ChildrenEnd);
    for (uint64_t cur = canada->read<uint64_t>(start); cur != end; cur += 0x10) {
        children.push_back(instance_t(canada->read<uint64_t>(cur)));
    }
    return children;
}

// find child by name
uint64_t rbx::instance_t::find_first_child(const std::string& child_name) const {
    for (const auto& child : get_children()) {
        if (child.get_name() == child_name)
            return child.address;
    }
    return 0;
}

// find child by class name
uint64_t rbx::instance_t::find_first_child_by_class(const std::string& class_name) const {
    for (const auto& child : get_children()) {
        if (child.get_class_name() == class_name)
            return child.address;
    }
    return 0;
}

// read parent
uint64_t rbx::instance_t::get_parent() const {
    return canada->read<uint64_t>(address + Offsets::Instance::Parent);
}

// read position (basepart -> position offset)
Vec3 rbx::instance_t::get_position() const {
    return canada->read<Vec3>(address + Offsets::BasePart::Position);
}

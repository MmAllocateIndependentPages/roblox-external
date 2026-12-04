// memory reader (external process memory access via winapi)
#pragma once
#include <windows.h>
#include <TlHelp32.h>
#include <cstdint>
#include <vector>
#include <string>
#include <memory>
#include "types.h"
#include "offsets.h"

// roblox instance wrapper (represents any roblox object in memory)
namespace rbx {
    class instance_t {
    public:
        uint64_t address; // memory address of this instance
        instance_t() : address(0) {}
        instance_t(uint64_t addr) : address(addr) {}
        std::string get_name() const;        // read instance name
        std::string get_class_name() const;  // read class name
        instance_t get_model_instance() const; // player -> character
        uint64_t get_team() const;
        std::vector<instance_t> get_children() const; // child instances
        uint64_t find_first_child(const std::string& name) const;
        uint64_t find_first_child_by_class(const std::string& class_name) const;
        uint64_t get_parent() const;
        Vec3 get_position() const;
    };
}

// memory reader class (wraps readprocessmemory for external access)
class canada_t {
public:
    void attach_to_process(const std::string& process_name);
    std::string read_string(uint64_t address); // read roblox sso string
    uint32_t get_process_id() { return process_id; }
    uint64_t get_module_address() { return module_address; }
    HANDLE get_process_handle() { return process_handle; }

    // templated read (reads any type from target process memory)
    template <typename T>
    T read(uint64_t address) {
        T buffer{};
        ReadProcessMemory(process_handle, reinterpret_cast<void*>(address), &buffer, sizeof(T), nullptr);
        return buffer;
    }

private:
    HANDLE process_handle = NULL;
    uint32_t process_id = 0;
    uint64_t module_address = 0; // base address of roblox exe
    uint32_t find_process_id(const std::string& name);
    uint64_t find_module_address(const std::string& name);
};

// global memory reader instance
inline std::unique_ptr<canada_t> canada = std::make_unique<canada_t>();

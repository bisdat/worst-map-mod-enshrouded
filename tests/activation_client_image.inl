// Map the sections of the pinned executable into private data. The fixture
// never loads the executable as a module or dispatches a game trampoline.
std::vector<uint8_t> clientImage;
uint8_t* clientText{};
size_t clientTextSize{};
bool LoadClientImage() {
    wchar_t path[32768];
    if (!GetEnvironmentVariableW(L"WM_FIXTURE_CLIENT", path, 32768)) return false;
    std::ifstream stream(std::filesystem::path(path), std::ios::binary);
    std::vector<uint8_t> file((std::istreambuf_iterator<char>(stream)), {});
    if (file.size() < 4096) return false;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(file.data());
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 2048) return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(file.data()+dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.TimeDateStamp != qualification::timestamp ||
        nt->OptionalHeader.SizeOfImage != qualification::imageSize) return false;
    clientImage.resize(nt->OptionalHeader.SizeOfImage);
    std::memcpy(clientImage.data(), file.data(), nt->OptionalHeader.SizeOfHeaders);
    auto* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i=0; i<nt->FileHeader.NumberOfSections; ++i, ++section) {
        if (reinterpret_cast<uint8_t*>(section+1)>file.data()+4096 ||
            uint64_t(section->PointerToRawData)+section->SizeOfRawData>file.size() ||
            uint64_t(section->VirtualAddress)+section->SizeOfRawData>clientImage.size()) return false;
        auto* at=clientImage.data()+section->VirtualAddress;
        std::memcpy(at,file.data()+section->PointerToRawData,section->SizeOfRawData);
        if (!std::memcmp(section->Name,".text",6)) {
            clientText=at;
            clientTextSize=std::min(section->Misc.VirtualSize,section->SizeOfRawData);
        }
    }
    // Absolute pointers in the reflected UI types must refer to this private copy.
    const auto& reloc = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    if (uint64_t(reloc.VirtualAddress) + reloc.Size > clientImage.size()) return false;
    const uintptr_t delta = reinterpret_cast<uintptr_t>(clientImage.data()) - nt->OptionalHeader.ImageBase;
    for (size_t off = 0; off < reloc.Size;) {
        if (reloc.Size - off < sizeof(IMAGE_BASE_RELOCATION)) return false;
        const auto* block = reinterpret_cast<const IMAGE_BASE_RELOCATION*>(clientImage.data() + reloc.VirtualAddress + off);
        const size_t size = block->SizeOfBlock;
        if (size < sizeof(*block) || size > reloc.Size - off || size % 2) return false;
        const auto* entries = reinterpret_cast<const WORD*>(block + 1);
        for (size_t i = 0; i < (size - sizeof(*block)) / sizeof(WORD); ++i) {
            if ((entries[i] >> 12) == IMAGE_REL_BASED_ABSOLUTE) continue;
            if ((entries[i] >> 12) != IMAGE_REL_BASED_DIR64) return false;
            const size_t at = size_t(block->VirtualAddress) + (entries[i] & 0xfff);
            if (at + sizeof(uintptr_t) > clientImage.size()) return false;
            uintptr_t address;
            std::memcpy(&address, clientImage.data() + at, sizeof(address));
            address += delta;
            std::memcpy(clientImage.data() + at, &address, sizeof(address));
        }
        off += size;
    }
    return clientText && clientTextSize;
}
uint8_t* FindInClient(const char* pattern, void*) {
    std::istringstream input(pattern);
    std::vector<int> bytes;
    for (std::string part; input>>part;)
        bytes.push_back(part[0]=='?' ? -1 : std::stoi(part,nullptr,16));
    if (bytes.empty() || bytes.front()<0 || bytes.size()>clientTextSize) return nullptr;
    auto* end=clientText+clientTextSize-bytes.size()+1;
    uint8_t* match=nullptr;
    for (auto* at=clientText; at<end; ++at) {
        at=static_cast<uint8_t*>(std::memchr(at,bytes.front(),end-at));
        if (!at) break;
        size_t i=1;
        while(i<bytes.size() && (bytes[i]<0 || bytes[i]==at[i])) ++i;
        if(i==bytes.size()) { if(match) return nullptr; match=at; }
    }
    return match;
}

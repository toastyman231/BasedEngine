#pragma once

#include <vfspp/VirtualFileSystem.hpp>
#include <vfspp/NativeFileSystem.hpp>
#include <vfspp/MemoryFileSystem.hpp>

#include "../Engine.h"
#include "../algo/Trie.h"
#include "../memory/MemoryPoolHeader.h"
#include "vfspp/IFile.h"

namespace based
{
    inline void SetupPathReplacements(TrieNode& root)
    {
        static bool bDoOnce = false;
        BASED_ASSERT(!bDoOnce, "Do not set up path replacements twice!");
        if (bDoOnce) return;

        // TBH I think we actually don't need any of these right now (or maybe even at all)
        /*AllocatorScope ac(ePoolIdentifier::kPersistentPool);
        
        TrieNode::Insert(root, "{PLATFORM}", PlatformEngine::GetPlatformFolder());*/
    }

    inline TrieNode g_PathReplacements;
    
    class BasedFileSystem final : public NonCopyable
    {
    public:
        void AddFileSystem(const vfspp::Alias& alias, vfspp::IFileSystemPtr filesystem)
        {
            m_pVFS->AddFileSystem(alias, filesystem);
        }

        void AddFileSystem(std::string alias, vfspp::IFileSystemPtr filesystem)
        {
            m_pVFS->AddFileSystem(alias, filesystem);
        }

        template <typename FileSystemType, typename... Args>
        [[nodiscard]] auto CreateFileSystem(const vfspp::Alias& alias, Args&&... args) -> std::optional<std::shared_ptr<FileSystemType>>
        {
            return m_pVFS->CreateFileSystem<FileSystemType>(alias, std::forward<Args>(args)...);
        }

        template <typename FileSystemType, typename... Args>
        [[nodiscard]] auto CreateFileSystem(std::string alias, Args&&... args) -> std::optional<std::shared_ptr<FileSystemType>>
        {
            return m_pVFS->CreateFileSystem<FileSystemType>(alias, std::forward<Args>(args)...);
        }

        void RemoveFileSystem(const vfspp::Alias& alias, vfspp::IFileSystemPtr filesystem)
        {
            m_pVFS->RemoveFileSystem(alias, filesystem);
        }

        void RemoveFileSystem(std::string alias, vfspp::IFileSystemPtr filesystem)
        {
            m_pVFS->RemoveFileSystem(alias, filesystem);
        }
        
        [[nodiscard]]
        bool HasFileSystem(const vfspp::Alias& alias, vfspp::IFileSystemPtr fileSystem) const
        {
            return m_pVFS->HasFileSystem(alias, fileSystem);
        }

        [[nodiscard]]
        bool HasFileSystem(std::string alias, vfspp::IFileSystemPtr fileSystem) const
        {
            return m_pVFS->HasFileSystem(alias, fileSystem);
        }
        
        void UnregisterAlias(const vfspp::Alias& alias)
        {
            m_pVFS->UnregisterAlias(alias);
        }

        void UnregisterAlias(std::string alias)
        {
            m_pVFS->UnregisterAlias(alias);
        }
        
        [[nodiscard]]
        bool IsAliasRegistered(const vfspp::Alias& alias) const
        {
            return m_pVFS->IsAliasRegistered(alias);
        }

        [[nodiscard]]
        bool IsAliasRegistered(std::string alias) const
        {
            return m_pVFS->IsAliasRegistered(alias);
        }

        [[nodiscard]]
        std::optional<std::reference_wrapper<const vfspp::VirtualFileSystem::FileSystemList>> GetFilesystems(const vfspp::Alias& alias)
        {
            return m_pVFS->GetFilesystems(alias);
        }

        [[nodiscard]]
        std::optional<std::reference_wrapper<const vfspp::VirtualFileSystem::FileSystemList>> GetFilesystems(std::string alias)
        {
            return m_pVFS->GetFilesystems(alias);
        }

        vfspp::IFilePtr OpenFile(const std::string& virtualPath, vfspp::IFile::FileMode mode)
        {
            std::string strResolvedPath = TrieNode::Replace(virtualPath, g_PathReplacements);
            return m_pVFS->OpenFile(strResolvedPath, mode);
        }

        bool IsFileExists(const std::string& virtualPath) const
        {
            std::string strResolvedPath = TrieNode::Replace(virtualPath, g_PathReplacements);
            return m_pVFS->IsFileExists(strResolvedPath);
        }

        std::vector<std::string> ListAllFiles() const
        {
            return m_pVFS->ListAllFiles();
        }
        
    private:
        friend BasedFileSystem& FileSystem();
        
        BasedFileSystem() : NonCopyable()
        {
            m_pVFS = std::make_shared<vfspp::VirtualFileSystem>();
        }
        ~BasedFileSystem() = default;
        
        vfspp::VirtualFileSystemPtr m_pVFS;
    };
    
    inline BasedFileSystem& FileSystem()
    {
        static BasedFileSystem instance;
        return instance;
    }

    class FileScope final : public NonCopyable
    {
    public:
        FileScope(const std::string& path, vfspp::IFile::FileMode mode = vfspp::IFile::FileMode::Read)
        {
            m_pFile = FileSystem().OpenFile(path, mode);
            BASED_ASSERT_FMT(m_pFile, "Error opening file {}!", path);
        }
        ~FileScope()
        {
            m_pFile->Close();
        }

        vfspp::IFilePtr operator ->() noexcept
        {
            return Get();
        }

        vfspp::IFilePtr Get()
        {
            return m_pFile;
        }

    private:
        vfspp::IFilePtr m_pFile;
    };

    bool InitializeRootFileSystem();

    std::string GetExecutableDirectory();
}

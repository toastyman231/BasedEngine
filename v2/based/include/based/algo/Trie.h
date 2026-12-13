#pragma once

namespace based
{
    struct TrieNode final
    {
        std::unordered_map<char, std::unique_ptr<TrieNode>> m_Children;
        std::string_view m_strReplacement;
        size_t m_stMatchLength = 0;
        bool m_bIsEnd = false;

        static void Insert(TrieNode& root, std::string_view key, std::string_view replacement)
        {
            TrieNode* pCurrent = &root;
            for (char ch : key) {
                if (!pCurrent->m_Children[ch]) {
                    pCurrent->m_Children[ch] = std::make_unique<TrieNode>();
                }
                pCurrent = pCurrent->m_Children[ch].get();
            }
            pCurrent->m_bIsEnd = true;
            pCurrent->m_strReplacement = replacement;
            pCurrent->m_stMatchLength = key.length();
        }

        static std::string Replace(std::string_view source, const TrieNode& root)
        {
            std::string result;
            // Over-allocate memory conservatively to completely eliminate mid-loop reallocations
            result.reserve(source.size()); 

            size_t i = 0;
            while (i < source.size())
            {
                const TrieNode* current = &root;
                size_t match_idx = i;
                const TrieNode* longest_match = nullptr;

                // Traverse the Trie to find the longest matching substring starting at index 'i'
                while (match_idx < source.size() && current->m_Children.contains(source[match_idx]))
                {
                    current = current->m_Children.at(source[match_idx]).get();
                    if (current->m_bIsEnd)
                    {
                        longest_match = current; // Tracks match (greedy/longest match strategy)
                    }
                    match_idx++;
                }

                if (longest_match)
                {
                    result.append(longest_match->m_strReplacement);
                    i += longest_match->m_stMatchLength; // Skip past the matched substring
                } else
                {
                    result.push_back(source[i]);
                    i++;
                }
            }
            return result;
        }
    };
}

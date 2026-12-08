// TrainedSpell.h
//
#pragma once
#include "XmlLib\DLMacros.h"

class TrainedSpell :
    public XmlLib::SaxContentElement
{
    public:
        TrainedSpell(void);
        TrainedSpell(const std::string& ct, size_t level, const std::string& spellName);
        TrainedSpell(const std::string& ct, size_t level, const std::string& spellName, size_t classLevel);
        void Write(XmlLib::SaxWriter * writer) const;

        bool operator==(const TrainedSpell & other) const;
        bool operator<(const TrainedSpell & other) const;

    protected:
        XmlLib::SaxContentElementInterface * StartElement(
                const XmlLib::SaxString & name,
                const XmlLib::SaxAttributes & attributes);

        virtual void EndElement();

        #define TrainedSpell_PROPERTIES(_) \
                DL_STRING(_, Class) \
                DL_SIMPLE(_, size_t, Level, 0) \
                DL_STRING(_, SpellName) \
                DL_OPTIONAL_SIMPLE(_, size_t, TrainedAtClassLevel, 0)

        DL_DECLARE_ACCESS(TrainedSpell_PROPERTIES)
        DL_DECLARE_VARIABLES(TrainedSpell_PROPERTIES)

        friend class Character;
        friend class Build;
};

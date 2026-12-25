#pragma once
// Local model import policy: header/digest integrity only, never publisher authentication.
#include "ModelCatalogue.h"
#include <string>
#include <string_view>
namespace WhisperDesktop::LocalModelImportPolicy {
 enum class Check : std::uint8_t { Accepted, UnsupportedExtension, InvalidMagic, ExtensionMismatch, InvalidDigest };
 inline bool equalNoCase(std::string_view a,std::string_view b) noexcept {if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i){char x=a[i],y=b[i];if(x>='A'&&x<='Z')x=static_cast<char>(x-'A'+'a');if(y>='A'&&y<='Z')y=static_cast<char>(y-'A'+'a');if(x!=y)return false;}return true;}
 inline bool validDigest(std::string_view d) noexcept{return ModelCatalogue::isHex(d,64);}
 inline Check inspect(std::string_view ext,std::uint32_t magic,ModelCatalogue::FileFormat& f) noexcept {
  if(equalNoCase(ext,".bin"))f=ModelCatalogue::FileFormat::ClassicGgml;else if(equalNoCase(ext,".gguf"))f=ModelCatalogue::FileFormat::Gguf;else return Check::UnsupportedExtension;
  if(!ModelCatalogue::isRecognizedMagic(magic))return Check::InvalidMagic;if(ModelCatalogue::formatFromMagic(magic)!=f)return Check::ExtensionMismatch;return Check::Accepted;
 }
 inline std::string managedFileName(std::string_view d,ModelCatalogue::FileFormat f){if(!validDigest(d))return{};if(f==ModelCatalogue::FileFormat::ClassicGgml)return "local-"+std::string(d)+".bin";if(f==ModelCatalogue::FileFormat::Gguf)return "local-"+std::string(d)+".gguf";return{};}
 inline bool parseManagedFileName(std::string_view leaf,std::string& digest,ModelCatalogue::FileFormat& f) noexcept {
  digest.clear();if(leaf.size()<74||leaf.substr(0,6)!="local-")return false;auto d=leaf.substr(6,64);if(!validDigest(d))return false;auto ext=leaf.substr(70);
  if(equalNoCase(ext,".bin"))f=ModelCatalogue::FileFormat::ClassicGgml;else if(equalNoCase(ext,".gguf"))f=ModelCatalogue::FileFormat::Gguf;else return false;
  try{digest.assign(d);}catch(...){return false;}return true;
 }
}

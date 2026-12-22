
#include "mod/playlayer_helpers.hpp"
#include "mod/record_gate.hpp"

#include <cstring>

#include <Geode/modify/CCHttpClient.hpp>
#include <Geode/modify/DS_Dictionary.hpp>
#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)
#include <Geode/modify/GDFileWriter.hpp>
#endif

using namespace p1;

class $modify(RecordGateHttp, cocos2d::extension::CCHttpClient) {
    GDSOLVER_HOOK_GUARD()
    void send(cocos2d::extension::CCHttpRequest* request) {

        bool deathUpload = false;
#ifdef GEODE_IS_WINDOWS
        if (g_netCatchTestOnly == 2) {
            const char* u = gate::requestUrl(request);
            deathUpload = u && std::strstr(u, "uploadGJDeathData") != nullptr;
        }
#endif
        if (netBlockActive() || deathUpload) {
            ++g_blockedSend;
#ifdef GEODE_IS_WINDOWS
            gate::noteBlocked(g_netCatchTestOnly && !botDriving() ? "net (netcatch_testonly)" : "net", g_blockedSend,
                              gate::describeRequest(gate::requestUrl(request), gate::requestType(request),
                                                    gate::requestDataSize(request)));
#endif
            return;
        }
#ifdef GEODE_IS_WINDOWS

        if (g_netTraceTestOnly) gate::nettrace::wrap(request);
#endif
        CCHttpClient::send(request);
    }
};

class $modify(RecordGateSave, DS_Dictionary) {
    GDSOLVER_HOOK_GUARD()
#if GEODE_COMP_GD_VERSION >= 22090
    bool saveRootSubDictToCompressedFile(char const* path, bool flag) {
        if (saveBlockActive()) {
            ++g_blockedSave;
            gate::noteBlocked("save", g_blockedSave, "DS_Dictionary compressed file " + gate::fileNameOf(path));
            return true;
        }
        return DS_Dictionary::saveRootSubDictToCompressedFile(path, flag);
    }
#else
    bool saveRootSubDictToCompressedFile(char const* path) {
        if (saveBlockActive()) {
            ++g_blockedSave;
            gate::noteBlocked("save", g_blockedSave, "DS_Dictionary compressed file " + gate::fileNameOf(path));
            return true;
        }
        return DS_Dictionary::saveRootSubDictToCompressedFile(path);
    }
#endif
    bool saveRootSubDictToFile(char const* path) {
        if (saveBlockActive()) {
            ++g_blockedSave;
            gate::noteBlocked("save", g_blockedSave, "DS_Dictionary file " + gate::fileNameOf(path));
            return true;
        }
        return DS_Dictionary::saveRootSubDictToFile(path);
    }
};

#if GEODE_COMP_GD_VERSION >= 22090 && defined(GEODE_IS_WINDOWS)

class $modify(RecordGateWriter, GDFileWriter) {
    GDSOLVER_HOOK_GUARD()
    static bool writeAtomic(std::string const& path, std::string const& data) {
        if (saveBlockActive()) {
            ++g_blockedSave;
            gate::noteBlocked("save", g_blockedSave,
                              "atomic writer " + gate::fileNameOf(path.c_str()) + " (" + std::to_string(data.size()) + " B)");
            return true;
        }
        return GDFileWriter::writeAtomic(path, data);
    }
};
#endif

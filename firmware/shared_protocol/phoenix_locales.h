#pragma once

/*
 * Shared Polaris One locale constants.
 *
 * Keep this list in sync with display_esp32s3/main/ui/phx_i18n.{h,c}.
 * Codes are compact BCP-47 language subtags; region variants such as
 * de-DE or zh-CN are accepted by prefix matching in the firmware.
 */

#define PHX_DEFAULT_LOCALE "en-US"

#define PHX_SUPPORTED_LOCALES_CSV \
    "en,de,fr,es,it,pt,nl,pl,cs,sk,sl,hr,hu,ro,bg,el,da,sv,fi,et,lv,lt,ga,mt,no,is,uk,ru,tr,sr,sq,mk,zh,ar"

#define PHX_SUPPORTED_LOCALES_JSON \
    "[\"en\",\"de\",\"fr\",\"es\",\"it\",\"pt\",\"nl\",\"pl\",\"cs\",\"sk\",\"sl\",\"hr\",\"hu\",\"ro\",\"bg\",\"el\",\"da\",\"sv\",\"fi\",\"et\",\"lv\",\"lt\",\"ga\",\"mt\",\"no\",\"is\",\"uk\",\"ru\",\"tr\",\"sr\",\"sq\",\"mk\",\"zh\",\"ar\"]"

#define PHX_RTL_LOCALES_CSV "ar"
#define PHX_RTL_LOCALES_JSON "[\"ar\"]"

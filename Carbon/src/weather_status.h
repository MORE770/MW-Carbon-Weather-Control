#pragma once
// Status is based on the smoothed native weather command, not a percentage display.
inline const wchar_t* weatherStatus(bool fog,bool en,bool ready,float value,float target){
 if(!ready)return en?L"Rain unavailable: conflict / signature":L"Дождь недоступен: конфликт / сигнатура";
 constexpr float eps=.001f;
 if(target>eps && value+eps<target)return fog?(en?L"Fog is appearing":L"Туман появляется"):(en?L"Rain is starting":L"Дождь начинается");
 if(target>eps)return fog?(en?L"Fog enabled successfully":L"Туман успешно включен"):(en?L"Rain enabled successfully":L"Дождь успешно включен");
 if(value>eps)return fog?(en?L"Fog is clearing":L"Туман рассеивается"):(en?L"Rain is stopping":L"Дождь прекращается");
 return fog?(en?L"Fog disabled":L"Туман отключен"):(en?L"Rain disabled":L"Дождь отключен");
}

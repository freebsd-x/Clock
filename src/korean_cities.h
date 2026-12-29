#pragma once

// The cities people look for, by their Korean names, and others in the same zone that have
// none of their own there (Beijing's is Shanghai's).

#include <string_view>

namespace zones {

struct KoreanCity { std::string_view zone, name, country, also; };
inline constexpr KoreanCity kKoreanCities[] = {
    {"Asia/Seoul", "서울", "대한민국", "부산 인천 대구 대전 광주 제주 Busan Incheon Jeju"}, {"Asia/Pyongyang", "평양", "북한", ""}, {"Asia/Tokyo", "도쿄", "일본", "동경 오사카 교토 후쿠오카 삿포로 나고야 Osaka Kyoto Fukuoka Sapporo"},
    {"Asia/Shanghai", "상하이", "중국", "상해 베이징 북경 광저우 선전 칭다오 Beijing Guangzhou Shenzhen"}, {"Asia/Urumqi", "우루무치", "중국", ""}, {"Asia/Hong_Kong", "홍콩", "홍콩", ""}, {"Asia/Macau", "마카오", "마카오", ""},
    {"Asia/Taipei", "타이베이", "대만", "타이완 가오슝 Kaohsiung"}, {"Asia/Ulaanbaatar", "울란바토르", "몽골", ""}, {"Asia/Manila", "마닐라", "필리핀", "세부 Cebu"},
    {"Asia/Ho_Chi_Minh", "호찌민", "베트남", "호치민 하노이 다낭 나트랑 Hanoi Da Nang"}, {"Asia/Bangkok", "방콕", "태국", "타이 치앙마이 푸껫 푸켓 Chiang Mai Phuket"}, {"Asia/Vientiane", "비엔티안", "라오스", ""},
    {"Asia/Phnom_Penh", "프놈펜", "캄보디아", "시엠레아프 Siem Reap"}, {"Asia/Yangon", "양곤", "미얀마", ""}, {"Asia/Kuala_Lumpur", "쿠알라룸푸르", "말레이시아", ""}, {"Asia/Kuching", "쿠칭", "말레이시아", "코타키나발루 Kota Kinabalu"},
    {"Asia/Singapore", "싱가포르", "싱가포르", ""}, {"Asia/Jakarta", "자카르타", "인도네시아", ""}, {"Asia/Makassar", "마카사르", "인도네시아", "발리 덴파사르 Bali Denpasar"}, {"Asia/Brunei", "브루나이", "브루나이", ""},
    {"Asia/Kolkata", "콜카타", "인도", "델리 뉴델리 뭄바이 벵갈루루 첸나이 Delhi Mumbai Bangalore Bengaluru Chennai"}, {"Asia/Colombo", "콜롬보", "스리랑카", ""}, {"Asia/Kathmandu", "카트만두", "네팔", ""}, {"Asia/Dhaka", "다카", "방글라데시", ""},
    {"Asia/Thimphu", "팀부", "부탄", ""}, {"Indian/Maldives", "몰디브", "몰디브", "말레"}, {"Asia/Karachi", "카라치", "파키스탄", "이슬라마바드 Islamabad"}, {"Asia/Kabul", "카불", "아프가니스탄", ""},
    {"Asia/Tashkent", "타슈켄트", "우즈베키스탄", ""}, {"Asia/Almaty", "알마티", "카자흐스탄", "아스타나 Astana"}, {"Asia/Bishkek", "비슈케크", "키르기스스탄", ""}, {"Asia/Tbilisi", "트빌리시", "조지아", ""}, {"Asia/Yerevan", "예레반", "아르메니아", ""}, {"Asia/Baku", "바쿠", "아제르바이잔", ""},
    {"Asia/Tehran", "테헤란", "이란", ""}, {"Asia/Baghdad", "바그다드", "이라크", ""}, {"Asia/Kuwait", "쿠웨이트", "쿠웨이트", ""}, {"Asia/Riyadh", "리야드", "사우디아라비아", "제다 Jeddah"}, {"Asia/Qatar", "카타르", "카타르", "도하 Doha"},
    {"Asia/Dubai", "두바이", "아랍에미리트", "아부다비 Abu Dhabi"}, {"Asia/Jerusalem", "예루살렘", "이스라엘", "텔아비브 Tel Aviv"}, {"Asia/Amman", "암만", "요르단", ""}, {"Asia/Beirut", "베이루트", "레바논", ""}, {"Asia/Damascus", "다마스쿠스", "시리아", ""},
    {"Asia/Vladivostok", "블라디보스토크", "러시아", ""}, {"Asia/Irkutsk", "이르쿠츠크", "러시아", ""}, {"Asia/Novosibirsk", "노보시비르스크", "러시아", ""}, {"Asia/Sakhalin", "사할린", "러시아", ""},
    {"Europe/Moscow", "모스크바", "러시아", "상트페테르부르크 Saint Petersburg"}, {"Europe/Istanbul", "이스탄불", "튀르키예", "터키 앙카라 Ankara"}, {"Europe/London", "런던", "영국", "맨체스터 에든버러 Manchester Edinburgh"}, {"Europe/Dublin", "더블린", "아일랜드", ""},
    {"Europe/Paris", "파리", "프랑스", "니스 Nice"}, {"Europe/Berlin", "베를린", "독일", "뮌헨 프랑크푸르트 함부르크 Munich Frankfurt Hamburg"}, {"Europe/Madrid", "마드리드", "스페인", "바르셀로나 Barcelona"}, {"Europe/Lisbon", "리스본", "포르투갈", "포르투 Porto"},
    {"Europe/Rome", "로마", "이탈리아", "밀라노 베네치아 피렌체 Milan Venice Florence"}, {"Europe/Vatican", "바티칸", "바티칸", ""}, {"Europe/Athens", "아테네", "그리스", ""}, {"Europe/Amsterdam", "암스테르담", "네덜란드", "로테르담 Rotterdam"}, {"Europe/Brussels", "브뤼셀", "벨기에", ""},
    {"Europe/Luxembourg", "룩셈부르크", "룩셈부르크", ""}, {"Europe/Zurich", "취리히", "스위스", "제네바 베른 Geneva Bern"}, {"Europe/Vienna", "빈", "오스트리아", "비엔나"}, {"Europe/Prague", "프라하", "체코", ""}, {"Europe/Budapest", "부다페스트", "헝가리", ""},
    {"Europe/Warsaw", "바르샤바", "폴란드", ""}, {"Europe/Copenhagen", "코펜하겐", "덴마크", ""}, {"Europe/Stockholm", "스톡홀름", "스웨덴", ""}, {"Europe/Oslo", "오슬로", "노르웨이", ""}, {"Europe/Helsinki", "헬싱키", "핀란드", ""}, {"Atlantic/Reykjavik", "레이캬비크", "아이슬란드", ""},
    {"Europe/Kyiv", "키이우", "우크라이나", "키예프"}, {"Europe/Bucharest", "부쿠레슈티", "루마니아", ""}, {"Europe/Sofia", "소피아", "불가리아", ""}, {"Europe/Belgrade", "베오그라드", "세르비아", ""}, {"Europe/Zagreb", "자그레브", "크로아티아", ""},
    {"Europe/Tallinn", "탈린", "에스토니아", ""}, {"Europe/Riga", "리가", "라트비아", ""}, {"Europe/Vilnius", "빌뉴스", "리투아니아", ""},
    {"Africa/Cairo", "카이로", "이집트", ""}, {"Africa/Casablanca", "카사블랑카", "모로코", ""}, {"Africa/Tunis", "튀니스", "튀니지", ""}, {"Africa/Algiers", "알제", "알제리", ""}, {"Africa/Lagos", "라고스", "나이지리아", ""}, {"Africa/Accra", "아크라", "가나", ""},
    {"Africa/Nairobi", "나이로비", "케냐", ""}, {"Africa/Addis_Ababa", "아디스아바바", "에티오피아", ""}, {"Africa/Dar_es_Salaam", "다르에스살람", "탄자니아", ""}, {"Africa/Johannesburg", "요하네스버그", "남아프리카 공화국", "남아공 케이프타운 Cape Town"},
    {"America/New_York", "뉴욕", "미국", "워싱턴 보스턴 애틀랜타 마이애미 필라델피아 Washington Boston Atlanta Miami Philadelphia"}, {"America/Detroit", "디트로이트", "미국", ""}, {"America/Chicago", "시카고", "미국", "댈러스 휴스턴 오스틴 Dallas Houston Austin"},
    {"America/Denver", "덴버", "미국", "솔트레이크시티 Salt Lake City"}, {"America/Phoenix", "피닉스", "미국", ""}, {"America/Los_Angeles", "로스앤젤레스", "미국", "엘에이 LA 샌프란시스코 시애틀 라스베이거스 샌디에이고 San Francisco Seattle Las Vegas San Diego"},
    {"America/Anchorage", "앵커리지", "미국", "알래스카 Alaska"}, {"Pacific/Honolulu", "호놀룰루", "미국", "하와이 Hawaii"}, {"America/Toronto", "토론토", "캐나다", "몬트리올 오타와 퀘벡 Montreal Ottawa Quebec"}, {"America/Vancouver", "밴쿠버", "캐나다", ""},
    {"America/Edmonton", "에드먼턴", "캐나다", "캘거리 Calgary"}, {"America/Winnipeg", "위니펙", "캐나다", ""}, {"America/Halifax", "핼리팩스", "캐나다", ""}, {"America/Mexico_City", "멕시코시티", "멕시코", ""}, {"America/Cancun", "칸쿤", "멕시코", ""}, {"America/Havana", "아바나", "쿠바", "하바나"},
    {"America/Panama", "파나마", "파나마", ""}, {"America/Bogota", "보고타", "콜롬비아", ""}, {"America/Lima", "리마", "페루", ""}, {"America/Santiago", "산티아고", "칠레", ""}, {"America/Argentina/Buenos_Aires", "부에노스아이레스", "아르헨티나", ""},
    {"America/Sao_Paulo", "상파울루", "브라질", "리우데자네이루 Rio de Janeiro"}, {"America/Montevideo", "몬테비데오", "우루과이", ""}, {"America/Caracas", "카라카스", "베네수엘라", ""},
    {"Australia/Sydney", "시드니", "호주", "오스트레일리아 캔버라 Canberra"}, {"Australia/Melbourne", "멜버른", "호주", "오스트레일리아"}, {"Australia/Brisbane", "브리즈번", "호주", "오스트레일리아 골드코스트 Gold Coast"}, {"Australia/Perth", "퍼스", "호주", "오스트레일리아"}, {"Australia/Adelaide", "애들레이드", "호주", "오스트레일리아"},
    {"Pacific/Auckland", "오클랜드", "뉴질랜드", "웰링턴 크라이스트처치 Wellington Christchurch"}, {"Pacific/Fiji", "피지", "피지", ""}, {"Pacific/Guam", "괌", "괌", ""}, {"Pacific/Saipan", "사이판", "북마리아나 제도", ""}, {"Pacific/Palau", "팔라우", "팔라우", ""}, {"Pacific/Tahiti", "타히티", "프랑스령 폴리네시아", ""},
};
// "": it has none here.
inline constexpr std::string_view koreanName(std::string_view zone) {
    for (const auto& c : kKoreanCities) if (c.zone == zone) return c.name;
    return {};
}

}  // namespace zones

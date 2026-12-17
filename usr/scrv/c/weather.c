#include <stdio.h>
#include <stdlib.h>
#include <string.h>

double extract_double(const char *json, const char *field) {
    char *ptr = strstr(json, field);
    if (ptr) {
        double val = 0.0;
        sscanf(ptr + strlen(field), "%lf", &val);
        return val;
    }
    return 0.0;
}

int extract_int(const char *json, const char *field) {
    char *ptr = strstr(json, field);
    if (ptr) {
        int val = 0;
        sscanf(ptr + strlen(field), "%d", &val);
        return val;
    }
    return -1;
}

// Nova versão robusta de extract_string para lidar com vírgulas dentro do valor
void extract_string(const char *json, const char *field, char *dest, size_t size) {
    char *ptr = strstr(json, field);
    if (ptr) {
        ptr += strlen(field);
        if (*ptr == '\"') ptr++;  // pula aspas iniciais
        char *end = strchr(ptr, '\"');
        if (end) {
            size_t len = end - ptr;
            if (len >= size) len = size - 1;
            strncpy(dest, ptr, len);
            dest[len] = '\0';
            return;
        }
    }
    strcpy(dest, "N/A");
}

int main() {
    char city[128];
    printf("Informe o nome da cidade (sem acento) / City Name: ");
    if (!fgets(city, sizeof(city), stdin)) return 1;
    city[strcspn(city, "\n")] = 0;

    // Substitui espaços por '+'
    char city_url[256] = {0};
    int i,j;
    for(i=0,j=0; city[i] && j<sizeof(city_url)-1; i++) {
        if(city[i]==' ') city_url[j++]='+';
        else city_url[j++]=city[i];
    }

    // Geocoding
    char geo_cmd[512];
    snprintf(geo_cmd, sizeof(geo_cmd),
        "carl -s -o - \"https://nominatim.openstreetmap.org/search?q=%s&format=json&limit=1\"",
        city_url);

    FILE *fp = popen(geo_cmd, "r");
    if(!fp) { perror("Erro geocoding"); return 1; }

    char geo_json[8192] = {0};
    char buffer[512];
    while(fgets(buffer,sizeof(buffer),fp)) strcat(geo_json,buffer);
    pclose(fp);

    if(strlen(geo_json)==0) { printf("Nenhuma resposta do geocoding.\n"); return 1; }

    // Captura o primeiro objeto da lista
    char *first_obj = strchr(geo_json,'{');
    if(!first_obj) { printf("Erro: objeto JSON não encontrado.\n"); return 1; }

    double lat = extract_double(first_obj,"\"lat\":\"");
    double lon = extract_double(first_obj,"\"lon\":\"");
    char display_name[512];
    extract_string(first_obj,"\"display_name\":\"",display_name,sizeof(display_name));

    if(lat==0.0 && lon==0.0) { printf("Não foi possível encontrar a cidade.\n"); return 1; }

    // Open-Meteo
    char weather_cmd[512];
    snprintf(weather_cmd,sizeof(weather_cmd),
        "carl -s -o - \"https://api.open-meteo.com/v1/forecast?latitude=%g&longitude=%g&current_weather=true\"",
        lat,lon);

    fp = popen(weather_cmd,"r");
    if(!fp) { perror("Erro clima"); return 1; }

    char weather_json[8192]={0};
    while(fgets(buffer,sizeof(buffer),fp)) strcat(weather_json,buffer);
    pclose(fp);

    char *cw_ptr = strstr(weather_json,"\"current_weather\":{");
    if(!cw_ptr) { printf("Bloco current_weather não encontrado.\n"); return 1; }

    double temperature = extract_double(cw_ptr,"\"temperature\":");
    double windspeed = extract_double(cw_ptr,"\"windspeed\":");
    int winddirection = extract_int(cw_ptr,"\"winddirection\":");
    int weathercode = extract_int(cw_ptr,"\"weathercode\":");

    const char *desc_pt="Desconhecido", *desc_en="Unknown";
    switch(weathercode){
        case 0: desc_pt="Céu limpo"; desc_en="Clear sky"; break;
        case 1: desc_pt="Parcialmente nublado"; desc_en="Partly cloudy"; break;
        case 2: desc_pt="Nublado"; desc_en="Cloudy"; break;
        case 3: desc_pt="Chuva leve"; desc_en="Light rain"; break;
        case 45: desc_pt="Neblina"; desc_en="Fog"; break;
        case 48: desc_pt="Gelo"; desc_en="Ice"; break;
        case 51: desc_pt="Chuva fraca"; desc_en="Drizzle"; break;
        case 61: desc_pt="Chuva"; desc_en="Rain"; break;
        case 80: desc_pt="Aguaceiro"; desc_en="Shower"; break;
        case 95: desc_pt="Tempestade"; desc_en="Storm"; break;
    }

    double temp_f = (temperature*9/5)+32;
    double wind_mph = windspeed*0.621371;

    printf("\n====================================================================\n");
    printf("Consulta de Clima / Weather Consult for SEGA DREAMCAST\n");
    printf("======================================================================\n");
    printf("Cidade / City: %s\n", display_name);
    printf("Latitude: %.4f\n", lat);
    printf("Longitude: %.4f\n", lon);
    printf("Temperatura(e): %.1f C (%.1f F)\n", temperature, temp_f);
    printf("Vento / Wind: %.1f km/h (%.1f mph)\n", windspeed, wind_mph);
    printf("Direcao do vento / Wind direction: %d deg\n", winddirection);
    printf("Condicao / Condition: %s / %s\n", desc_pt, desc_en);
    printf("====================================================================\n\n");
    printf("Consulte outra cidade ou Control+C para sair\n");
    printf("Enter another city or Control+C to exit\n\n");

    main();
}


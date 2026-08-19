#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <sstream>
#include <filesystem>

namespace fs = std::filesystem;

// Supprime les espaces
std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t");
    size_t end = s.find_last_not_of(" \t");
    if (start == std::string::npos) return "";
    return s.substr(start, end - start + 1);
}

// Nettoie les conditions ET gère les comparaisons de strings
std::string clean_cond(std::string s, const std::map<std::string,std::string>& vars) {
    s = trim(s);
    if (!s.empty() && s.back() == '{') {
        s.pop_back();
    }
    s = trim(s);
    
    // Détecter les comparaisons de strings (var == "..." ou var != "...")
    size_t eq_pos = s.find("==");
    size_t neq_pos = s.find("!=");
    
    if (eq_pos != std::string::npos || neq_pos != std::string::npos) {
        bool is_equal = (eq_pos != std::string::npos);
        size_t op_pos = is_equal ? eq_pos : neq_pos;
        
        std::string left = trim(s.substr(0, op_pos));
        std::string right = trim(s.substr(op_pos + 2));
        
        // Vérifier si c'est une comparaison de string
        bool left_is_string = (vars.find(left) != vars.end() && vars.at(left) == "string");
        bool right_is_string = (right.front() == '"' && right.back() == '"');
        
        if (left_is_string && right_is_string) {
            // Remplacer par strcmp
            if (is_equal) {
                return "strcmp(" + left + ", " + right + ") == 0";
            } else {
                return "strcmp(" + left + ", " + right + ") != 0";
            }
        }
    }
    
    return s;
}

// Transforme "test.txt" en "test_txt" (pour variable C valide)
std::string sanitize_var_name(std::string s) {
    std::string res = "";
    for (char c : s) {
        if (isalnum(c)) res += c;
        else res += '_'; 
    }
    return res;
}

// Lit un fichier et echappe les caracteres pour le C
std::string read_and_escape_file(std::string path) {
    std::ifstream f(path);
    if (!f) return ""; 
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::string escaped = "";
    for (char c : content) {
        if (c == '"') escaped += "\\\"";      
        else if (c == '\\') escaped += "\\\\"; 
        else if (c == '\n') escaped += "\\n";  
        else if (c == '\r') continue;          
        else escaped += c;
    }
    return escaped;
}

// Liste tous les fichiers .csy dans le repertoire courant
std::vector<std::string> list_csy_files() {
    std::vector<std::string> csy_files;
    try {
        for (const auto& entry : fs::directory_iterator(".")) {
            if (entry.is_regular_file()) {
                std::string filename = entry.path().filename().string();
                if (filename.size() >= 4 && filename.substr(filename.size() - 4) == ".csy") {
                    csy_files.push_back(filename);
                }
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Erreur lors de la recherche des fichiers: " << e.what() << std::endl;
    }
    return csy_files;
}

// Affiche le menu et retourne le fichier choisi
std::string show_menu() {
    std::vector<std::string> files = list_csy_files();
    
    if (files.empty()) {
        std::cout << "\n=================================\n";
        std::cout << "  Aucun fichier .csy trouve!\n";
        std::cout << "=================================\n\n";
        return "";
    }

    std::cout << "\n=================================\n";
    std::cout << "   COMPILATEUR CSYC v1.2\n";
    std::cout << "=================================\n\n";
    std::cout << "Fichiers .csy disponibles:\n\n";
    
    for (size_t i = 0; i < files.size(); i++) {
        std::cout << "  [" << (i + 1) << "] " << files[i] << "\n";
    }
    
    std::cout << "  [0] Quitter\n";
    std::cout << "\n=================================\n";
    std::cout << "Votre choix: ";
    
    int choice;
    std::cin >> choice;
    
    if (choice == 0 || choice < 0 || choice > (int)files.size()) {
        return "";
    }
    
    return files[choice - 1];
}

// Fonction de compilation
bool compile_file(const std::string& filename) {
    std::ifstream in(filename);
    if (!in) { 
        std::cout << "\n[ERREUR] Impossible d'ouvrir le fichier: " << filename << "\n"; 
        return false; 
    }

    std::ofstream out("out.c");
    out << "#include <stdio.h>\n#include <stdbool.h>\n#include <stdlib.h>\n#include <time.h>\n#include <windows.h>\n#include <string.h>\n#include <conio.h>\n\n";

    std::vector<std::string> functions; 
    std::map<std::string,std::string> declared_vars; 
    
    out << "char* _app_title = \"Application\";\n\n";

    // PREMIERE PASSE
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.rfind("fid ",0)==0) {
            std::string fname = line.substr(4);
            fname.erase(std::remove(fname.begin(), fname.end(), '{'), fname.end());
            fname = trim(fname);
            if (fname != "main") {
                functions.push_back(fname);
                out << "void " << fname << "();\n"; 
            }
        }
    }
    out << "\n"; 

    // DEUXIEME PASSE
    in.clear();
    in.seekg(0, std::ios::beg);
    bool is_in_main = false;

    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty()) continue;

        // --- KEY.PRESS et KEY.PRESSED (key.press::"w" ou key.pressed::"w") ---
        if (line.find("key.press::") != std::string::npos || line.find("key.pressed::") != std::string::npos) {
            size_t key_pos = line.find("key.press::");
            size_t offset = 11;
            if (key_pos == std::string::npos) {
                key_pos = line.find("key.pressed::");
                offset = 13;
            }
            
            std::string rest_of_line = trim(line.substr(key_pos + offset));
            std::string key_str = rest_of_line;
            
            // Enlever les guillemets et trouver l'accolade
            bool has_brace = (key_str.find('{') != std::string::npos);
            key_str = key_str.substr(0, key_str.find('{'));
            key_str.erase(std::remove(key_str.begin(), key_str.end(), '"'), key_str.end());
            key_str = trim(key_str);
            
            if (!key_str.empty()) {
                char key_char = toupper(key_str[0]); // Convertir en majuscule
                out << "if (GetAsyncKeyState('" << key_char << "') & 0x8000)";
                if (has_brace) {
                    out << " {\n";
                } else {
                    out << "\n";
                }
            }
            continue;
        }

        // --- WAIT (wait::ms) ---
        if (line.rfind("wait::", 0) == 0) {
            std::string arg = trim(line.substr(6));
            out << "Sleep(" << arg << ");\n";
            continue;
        }

        // --- SOUND (sound::freq:duration) ---
        size_t sound_pos = line.find("sound::");
        if (sound_pos != std::string::npos) {
            std::string params = trim(line.substr(sound_pos + 7));
            size_t colon = params.find(':');
            if (colon != std::string::npos) {
                std::string freq = params.substr(0, colon);
                std::string dur = params.substr(colon + 1);
                out << "Beep(" << freq << ", " << dur << ");\n";
            }
            continue;
        }

        // --- #TAKE ---
        if (line.rfind("#take", 0) == 0) {
            size_t open_br = line.find('{');
            size_t close_br = line.find('}');
            if (open_br != std::string::npos && close_br != std::string::npos) {
                std::string path = line.substr(open_br + 1, close_br - open_br - 1);
                if (path == "ui") continue;
                std::string var_name = sanitize_var_name(path);
                std::string content = read_and_escape_file(path);
                out << "char* " << var_name << " = \"" << content << "\";\n";
                declared_vars[var_name] = "string"; 
            }
            continue;
        }

        // --- UI ---
        if (line.rfind("from{ui}", 0) == 0) { out << "// Bloc UI\n"; continue; }
        // Accepter à la fois ui.init et init.ui
        if (line == "init.ui" || line == "ui.init") { 
            out << "system(\"color 0F\");\nsystem(\"mode con: cols=80 lines=25\");\n"; 
            continue; 
        }
        if (line == "ui.hide_console") { out << "ShowWindow(GetConsoleWindow(), SW_HIDE);\n"; continue; }
        if (line.find("ui.title =") != std::string::npos || line.find("title.ui =") != std::string::npos) {
            std::string title = trim(line.substr(line.find('=') + 1));
            out << "_app_title = " << title << ";\nSetConsoleTitle(" << title << ");\n";
            continue;
        }

        // --- VARIABLES ---
        if (line.rfind("ini ",0)==0) {
            std::string rest = line.substr(4);
            size_t space1 = rest.find(' ');
            if (space1 == std::string::npos) continue;
            std::string type = trim(rest.substr(0,space1));
            std::string name_val = trim(rest.substr(space1+1));
            size_t eq = name_val.find('=');
            std::string name = trim(name_val.substr(0,eq));
            std::string value = (eq != std::string::npos) ? trim(name_val.substr(eq+1)) : "0";
            if (declared_vars.find(name) == declared_vars.end()) {
                declared_vars[name] = type;
                if (type == "string") out << "char " << name << "[256] = " << value << ";\n";
                else out << type << " " << name << " = " << value << ";\n";
            }
            continue;
        }

        // --- INPUT ---
        if (line.find("inp::") != std::string::npos) {
             size_t inp_pos = line.find("inp::");
             std::string left_part = trim(line.substr(0, line.find('=')));
             std::string prompt = trim(line.substr(inp_pos + 5));
             out << "ShowWindow(GetConsoleWindow(), SW_SHOW);\n";
             out << "printf(" << prompt << ");\n";
             if (declared_vars.find(left_part) != declared_vars.end()) {
                 std::string type = declared_vars[left_part];
                 if (type == "float") out << "scanf(\"%f\", &" << left_part << ");\n";
                 else if (type == "string") out << "scanf(\"%s\", " << left_part << ");\n"; 
                 else out << "scanf(\"%d\", &" << left_part << ");\n";
             }
             continue;
        }
        
        // --- COMMANDES STANDARD ---
        if (line == "cls") { out << "system(\"cls\");\n"; continue; }
        
        // RND
        size_t rnd_pos = line.find("rnd::");
        if (rnd_pos != std::string::npos) {
             std::string left_part = trim(line.substr(0, line.find('=')));
             std::string range = trim(line.substr(rnd_pos + 5));
             size_t colon = range.find(':');
             std::string s_min = range.substr(0, colon); std::string s_max = range.substr(colon+1);
             out << left_part << " = rand() % (" << s_max << " - " << s_min << " + 1) + " << s_min << ";\n";
             continue;
        }

        // FID
        if (line.rfind("fid ",0)==0) {
            std::string fname = line.substr(4);
            fname.erase(std::remove(fname.begin(), fname.end(), '{'), fname.end());
            fname = trim(fname);
            if (fname == "main") { is_in_main = true; out << "int main() {\nsrand(time(NULL));\n"; }
            else { is_in_main = false; out << "void " << fname << "() {\n"; }
            continue;
        }
        
        // UI MSG
        if (line.rfind("ui.msg::", 0) == 0) {
            std::string arg = trim(line.substr(8)); 
            out << "{\nchar _msg_buffer[2048];\n"; 
            if (arg.front()=='"' && arg.back()=='"') {
                std::string content = arg.substr(1, arg.size()-2);
                std::string format_str = "";
                std::vector<std::string> args_list;
                bool inside_var = false; std::string current_var = "";
                for (size_t i = 0; i < content.size(); i++) {
                    char c = content[i];
                    if (c == '{') { inside_var = true; }
                    else if (c == '}') {
                        if (inside_var) {
                            std::string safe_var = sanitize_var_name(current_var);
                            std::string type = "int";
                            if (declared_vars.find(safe_var) != declared_vars.end()) type = declared_vars[safe_var];
                            if (type == "float") format_str += "%.2f"; 
                            else if (type == "string") format_str += "%s"; 
                            else format_str += "%d";
                            args_list.push_back(safe_var); current_var = ""; inside_var = false;
                        } else format_str += c;
                    } else { if (inside_var) current_var += c; else format_str += c; }
                }
                out << "sprintf(_msg_buffer, \"" << format_str << "\"";
                for (const auto& v : args_list) out << ", " << v;
                out << ");\n";
            }
            out << "MessageBox(NULL, _msg_buffer, _app_title, MB_OK | MB_ICONINFORMATION);\n";
            out << "}\n"; 
            continue;
        }

        // --- ELIF ---
        if (line.rfind("elif ", 0) == 0) {
            out << "else if (" << clean_cond(line.substr(5), declared_vars) << ") {\n";
            continue;
        }
        
        if (line.rfind("else", 0) == 0) { if (line.find('{') != std::string::npos) out << "else {\n"; else out << "else\n"; continue; }
        if (line=="}") { out << "}\n"; continue; }

        // --- WRT ---
        if (line.rfind("wrt::",0)==0) {
            std::string arg = trim(line.substr(5));
            if (arg.front()=='"' && arg.back()=='"') {
                std::string content = arg.substr(1, arg.size()-2);
                std::string format_str = "";
                std::vector<std::string> args_list;
                bool inside_var = false; std::string current_var = "";
                for (size_t i = 0; i < content.size(); i++) {
                    char c = content[i];
                    if (c == '{') inside_var = true;
                    else if (c == '}') {
                        if (inside_var) {
                            std::string safe_var = sanitize_var_name(current_var); 
                            std::string type = "int";
                            if (declared_vars.find(safe_var) != declared_vars.end()) type = declared_vars[safe_var];
                            if (type == "float") format_str += "%.2f"; 
                            else if (type == "string") format_str += "%s";
                            else format_str += "%d";
                            args_list.push_back(safe_var); current_var = ""; inside_var = false;
                        } else format_str += c;
                    } else { if (inside_var) current_var += c; else format_str += c; }
                }
                out << "printf(\"" << format_str << "\\n\"";
                for (const auto& v : args_list) out << ", " << v;
                out << ");\n";
            } else {
                if (arg.front()=='{' && arg.back()=='}') arg = arg.substr(1, arg.size()-2);
                std::string safe_var = sanitize_var_name(arg);
                if (declared_vars.find(safe_var) != declared_vars.end()) {
                    std::string type = declared_vars[safe_var];
                    if (type == "float") out << "printf(\"%.2f\\n\", " << safe_var << ");\n";
                    else if (type == "string") out << "printf(\"%s\\n\", " << safe_var << ");\n";
                    else out << "printf(\"%d\\n\", " << safe_var << ");\n";
                } else {
                    out << "printf(\"%d\\n\", " << safe_var << ");\n";
                }
            }
            continue;
        }

        // --- IF et WHILE avec support des comparaisons de strings ---
        if (line.rfind("if ",0)==0) { 
            out << "if (" << clean_cond(line.substr(3), declared_vars) << ") {\n"; 
            continue; 
        }
        if (line.rfind("while ",0)==0) { 
            out << "while (" << clean_cond(line.substr(6), declared_vars) << ") {\n"; 
            continue; 
        }
        
        if (line.find('=')!=std::string::npos) { out << line << ";\n"; continue; }
        if (line.find('(') != std::string::npos && line.back() == ')') { out << line << ";\n"; } 
        else { out << line << "();\n"; }
    }

    out.close();
    in.close();
    
    // Extraction du nom sans extension pour l'exe
    std::string exe_name = filename.substr(0, filename.size() - 4) + ".exe";
    
    std::cout << "\n[COMPILATION] Conversion en C...\n";
    std::cout << "[COMPILATION] Generation de l'executable...\n";
    
    std::string gcc_cmd = "gcc out.c -o " + exe_name + " 2>compile_errors.txt";
    int result = system(gcc_cmd.c_str());
    
    if (result == 0) {
        std::cout << "[SUCCES] Executable cree: " << exe_name << "\n\n";
        return true;
    } else {
        std::cout << "[ERREUR] Echec de la compilation!\n";
        std::cout << "Consultez compile_errors.txt pour plus de details.\n\n";
        return false;
    }
}

int main(int argc, char* argv[]) {
    // Si un argument est fourni, utiliser l'ancien comportement
    if (argc >= 2) {
        std::string filename = argv[1];
        return compile_file(filename) ? 0 : 1;
    }
    
    // Sinon, afficher le menu interactif
    while (true) {
        std::string chosen_file = show_menu();
        
        if (chosen_file.empty()) {
            std::cout << "\nAu revoir!\n";
            break;
        }
        
        compile_file(chosen_file);
        
        std::cout << "Appuyez sur Entree pour continuer...";
        std::cin.ignore();
        std::cin.get();
        system("cls");
    }
    
    return 0;
}
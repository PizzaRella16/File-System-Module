#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>

#define MAX_PATH_LEN PATH_MAX

#define ERR_MSG(DBG_MSG) { \
        perror(DBG_MSG); \
}

void listDir(char *dirName, int rec, int perm, int size, int size_value)
{
	DIR* dir;
	struct dirent *dirEntry;
	struct stat inode;
	char name[MAX_PATH_LEN];

	dir = opendir(dirName);
	if (dir == 0) {
		exit(4);
	}

	// iterate the directory contents
	while ((dirEntry=readdir(dir)) != 0) {
		int print = 0;
		if (strcmp(dirEntry->d_name, ".") == 0 || strcmp(dirEntry->d_name, "..") == 0) {
    		continue;
		}
		// build the complete path to the element in the directory
		if (snprintf(name, sizeof(name), "%s/%s", dirName, dirEntry->d_name) >= (int)sizeof(name)) {
			continue;	// path too long for the buffer, skip it
		}
		
		// get info about the directory's element
		if (lstat(name, &inode) < 0) {
			continue;
		}

		if (size == 1 && size_value > 0){	//filtering option
			if (S_ISREG(inode.st_mode) && inode.st_size > size_value){		//if file and bytes size > value
				print = 1;
			}
		}

		if (perm == 1){	//filtering option
			if (inode.st_mode & S_IXUSR){	//if owner has execution perm
				print = 1;
			}
		}

		if (print == 1){
			printf("%s/%s\n", dirName, dirEntry->d_name);
		}
		else if(print == 0 && perm == 0 && size == 0){
			printf("%s/%s\n", dirName, dirEntry->d_name);
		}

		if (rec == 1 && S_ISDIR(inode.st_mode)){	//recursion
			listDir(name, rec, perm, size, size_value);	
		}
	}

	closedir(dir);
}

int parse(char *fileName, int need_print){
	int fd = 0;
	int nr_bytes_read = 0;
	char buff[100];
	fd = open(fileName, O_RDONLY);

	if (fd == -1){
		exit(4);
    }

	//getting header location

	lseek(fd, -4, SEEK_END);
	if (read(fd, buff, 2) != 2) exit(4);
	unsigned short header_size_raw;
	memcpy(&header_size_raw, buff, sizeof(header_size_raw));
	int header_size = header_size_raw;

	int file_size = lseek(fd, 0, SEEK_END);

	int header_start = file_size - header_size;

	//check value of magic field------------------------------------
	lseek(fd, -2, SEEK_END);
	nr_bytes_read = read(fd, buff, 2);
	buff[2] = '\0';

	if (nr_bytes_read < 2)exit(4);

	if (!(buff[0] == 'p' && buff[1] == 'G')){
		if (need_print == 1)printf("ERROR\nwrong magic");
		close(fd);
		return -1;
	}

	//check file version--------------------------------------------
	lseek(fd, header_start, SEEK_SET);
	nr_bytes_read = read(fd, buff, 4);

	if (nr_bytes_read < 4)exit(4);

	int version;
	memcpy(&version, buff, sizeof(version));	//to look at the 4 bytes as a int
	if (!(version >= 45 && version <= 110)){
		if (need_print == 1) printf("ERROR\nwrong version");
		close(fd);
		return -1;
	}

	//check no. of sections-----------------------------------------
	lseek(fd, header_start + 4, SEEK_SET);
	nr_bytes_read = read(fd, buff, 1);
	if (nr_bytes_read < 1)exit(4);

	int nr_sections = (unsigned char)buff[0];
	if (!(nr_sections == 2 || (nr_sections >= 4 && nr_sections <= 16))) {
		if (need_print == 1)printf("ERROR\nwrong sect_nr");
		close(fd);
		return -1;
	}

	//check section's types------------------------------------------
	for(int i = 0; i < nr_sections; i++){
		int current_section_offset = header_start + 5 + (i * 27);
		lseek(fd, current_section_offset + 18, SEEK_SET);
		nr_bytes_read = read(fd, buff, 1);
		if (nr_bytes_read < 1)exit(4);
		unsigned char type = (unsigned char)buff[0];

    	if (!(type == 0x11 || type == 0x27 || type == 0x4D || 
        	type == 0x46 || type == 0x58 || type == 0x25)) {
			if (need_print == 1)printf("ERROR\nwrong sect_types");
			close(fd);
			return -1;
		}
	}
	//printing-------------------------------------------------------

	if (need_print == 1){
		printf("SUCCESS\n");
		printf("version=%d\n", version);
		printf("nr_sections=%d\n", nr_sections);
	}
	
	//for displaying info for the sections
	for(int i = 0; i < nr_sections; i++){
		int current_section_offset = header_start + 5 + (i * 27);
		//name
		lseek(fd, current_section_offset, SEEK_SET);
		nr_bytes_read = read(fd, buff, 18);
		buff[18] = '\0';
		if (nr_bytes_read < 18)exit(4);
		char name[19];
		strncpy(name, buff, 18);
		name[18] = '\0';

		//type
		lseek(fd, current_section_offset + 18, SEEK_SET);
		nr_bytes_read = read(fd, buff, 1);
		if (nr_bytes_read < 1)exit(4);
		unsigned char type = (unsigned char)buff[0];

		//size
		lseek(fd, current_section_offset + 23, SEEK_SET);
		nr_bytes_read = read(fd, buff, 4);
		if (nr_bytes_read < 4)exit(4);
		int size;
		memcpy(&size, buff, sizeof(size));

		if (need_print == 1){
			printf("section%d: %s %d %d\n", i+1, name, type, size);
		}
	}
	close(fd);
	return 0;
}

void extract(char *fileName, int section, int line){
	int fd = 0;
	int nr_bytes_read = 0;
	char buff[100];
	fd = open(fileName, O_RDONLY);

	if (fd == -1){
		printf("ERROR\ninvalid file");
		exit(4);
    }

	//if(parse(fileName, 0) != 0){//check if valid file type
	//	exit(4);
	//}	

	//see where header start
	lseek(fd, -4, SEEK_END);
	if (read(fd, buff, 2) != 2) exit(4);
	unsigned short header_size_raw;
	memcpy(&header_size_raw, buff, sizeof(header_size_raw));
	int header_size = header_size_raw;

	int file_size = lseek(fd, 0, SEEK_END);
	int header_start = file_size - header_size;

	//see if enough sections
	lseek(fd, header_start + 4, SEEK_SET);
	nr_bytes_read = read(fd, buff, 1);
	if (nr_bytes_read < 1){
		exit(4);
	}
	int nr_sections = (unsigned char)buff[0];
	if (section < 1 || nr_sections < section){
		printf("ERROR\ninvalid section");
		exit(4);
	}

	//find section offset, that will tell where the lines begins
	int section_offset = header_start + 5 + 19 + ((section - 1) * 27);
	lseek(fd, section_offset, SEEK_SET);
	nr_bytes_read = read(fd, buff, 4);
	if (nr_bytes_read < 4)exit(4);
	int first_line_offset;
	memcpy(&first_line_offset, buff, sizeof(first_line_offset));

	//looking for the specified line
	lseek(fd, first_line_offset, SEEK_SET);
	int line_count = 1;
	int line_offset = first_line_offset;

	if (line > 1){
		int found = 0;
		char c;
		while(read(fd, &c, 1) == 1 && c != 0x00){
			if (c == 0x0A) { // Found a newline
                line_count++;
                if (line_count == line) {
                    // Get the exact file offset right after the \n
                    line_offset = lseek(fd, 0, SEEK_CUR);
                    found = 1;
                    break;
                }
            }
		}
		if(found == 0){
			printf("ERROR\ninvalid line");
			exit(4);
		}
	}

	//reading line
	int length = 0;
	int capacity = 4096;	//random value i choose to start from
	char *line_buff = malloc(capacity);	//for larger sections //line stored here
	if (line_buff == NULL) {
		perror("Memory allocation failed");
		close(fd);
		exit(4);
	}
	char read_buff[1024];	//line read in chunks here
	int bytes_read = 0;
	int end_of_line = 0;

	lseek(fd, line_offset, SEEK_SET);

	while (!end_of_line && (bytes_read = read(fd, read_buff, sizeof(read_buff))) > 0) {
    	for (int i = 0; i < bytes_read; i++) {
        	char current_byte = read_buff[i];
        
        	if (current_byte == '\n' || current_byte == '\0') {
            	end_of_line = 1;
            	break;
        	}

        	// check if we need more space in the buffer
        	if (length >= capacity - 1) {
            	capacity *= 2; // Double the capacity
            	char *temp = realloc(line_buff, capacity);
            	if (temp == NULL) {
                	perror("Memory reallocation failed");
               	 	free(line_buff);
                	close(fd);
					exit(4);
            	}
            	line_buff = temp;
        	}
        
        	line_buff[length++] = current_byte;
    	}
	}
	line_buff[length] = '\0';

	//reversing the line
	int left = 0;
	int right = length - 1;

	while(left < right){
		char temp = line_buff[left];
        line_buff[left] = line_buff[right];
        line_buff[right] = temp;

        left++;
        right--;
	}

	printf("SUCCESS\n");
    printf("%s\n", line_buff);

	free(line_buff);
    close(fd);
}

int findall_check_SF(char *fileName){
	int fd = 0;
	int nr_bytes_read = 0;
	char buff[100];
	fd = open(fileName, O_RDONLY);

	if (fd == -1){
		exit(4);
    }

	if(parse(fileName, 0) != 0){//check if valid file type
		close(fd);
		return 0;
	}	

	//see where header start
	lseek(fd, -4, SEEK_END);
	if (read(fd, buff, 2) != 2) exit(4);
	unsigned short header_size_raw;
	memcpy(&header_size_raw, buff, sizeof(header_size_raw));
	int header_size = header_size_raw;

	int file_size = lseek(fd, 0, SEEK_END);
	int header_start = file_size - header_size;

	//see if enough sections (atleast 1)
	lseek(fd, header_start + 4, SEEK_SET);
	nr_bytes_read = read(fd, buff, 1);
	if (nr_bytes_read < 1)exit(4);
	int nr_sections = (unsigned char)buff[0];
	if (nr_sections < 1){
		exit(4);
	}

	//go through sections, and lines, until we find (or not) a section with exactly 15 lines
	int i = 1;
	//int capacity = 4096;	//random value i choose to start from
	char read_buff[2048];	//line read in chunks here
	int bytes_read = 0;
	int section_header_offset;
    int data_offset;
	int end_of_line;
	while(i <= nr_sections){
		section_header_offset = header_start + 5 + ((i - 1) * 27);
		lseek(fd, section_header_offset + 19, SEEK_SET);
        if (read(fd, &data_offset, 4) != 4) exit(4);
		lseek(fd, data_offset, SEEK_SET);

		int line_count = 1;
		end_of_line = 0;
		while (!end_of_line && (bytes_read = read(fd, read_buff, sizeof(read_buff))) > 0) {
    		for (int j = 0; j < bytes_read; j++) {
        		char current_byte = read_buff[j];
        
        		if (current_byte == 0x00) {
            		end_of_line = 1;
            		break;
        		}
				if (current_byte == 0x0a){
					line_count++;
					if (line_count > 15){
						end_of_line = 1;
						break;
					}
				}
    		}
		}
		if (line_count == 15){
			close(fd);
			return 1;
		}
		i++;
	}
	close(fd);
	return 0;
}

void findall(char *dirName){
	DIR* dir;
	struct dirent *dirEntry;
	struct stat inode;
	char name[MAX_PATH_LEN];

	dir = opendir(dirName);
	if (dir == 0) {
		exit(4);
	}

	while ((dirEntry=readdir(dir)) != 0) {
		if (strcmp(dirEntry->d_name, ".") == 0 || strcmp(dirEntry->d_name, "..") == 0) {
    		continue;
		}
		// build the complete path to the element in the directory
		if (snprintf(name, sizeof(name), "%s/%s", dirName, dirEntry->d_name) >= (int)sizeof(name)) {
			continue;	// path too long for the buffer, skip it
		}
		
		// get info about the directory's element
		if (lstat(name, &inode) < 0) {
			continue;
		}

		if (S_ISREG(inode.st_mode)){	//if file
			if (findall_check_SF(name) == 1){			//if condition checked, print
				printf("%s/%s\n", dirName, dirEntry->d_name);
			}
		}

		if (S_ISDIR(inode.st_mode)){	//recursion if directory
			//if (strcmp(dirEntry->d_name, "_corrupted") != 0){
				findall(name);	
			//}
		}
	}

	closedir(dir);
}

int main(int argc, char **argv)
{
    if(argc >= 2) {
        //2.2 variant output
        if(strcmp(argv[1], "variant") == 0) {
            printf("38215\n");
        }

        //2.3 listing directory contents
		if(strcmp(argv[1], "list") == 0){
			int has_path = 0;
			char *dir_path = NULL;
			int has_recursive = 0;
			int has_size = 0;
			long value = 0;
			int has_perm = 0;
			for(int i = 2; i < argc; i++){		//first, i checked for what parameters were called, no mather the order in the terminal
				if (strncmp(argv[i], "path=", 5) == 0){
					dir_path = argv[i] + 5;
					has_path = 1;
				}
				else if (strcmp(argv[i], "recursive") == 0){
					has_recursive = 1;
				}
				else if (strncmp(argv[i], "size_greater=", 13)  == 0){
					value = atol(argv[i] + 13);
					has_size = 1;
				}
				else if (strcmp(argv[i], "has_perm_execute")  == 0){
					has_perm = 1;
				}
			}

			if (has_path == 1){
				//check if really a directory
            	struct stat fileMetadata;
	        	if (stat(dir_path, &fileMetadata) < 0) {  // get info 
		        	printf("ERROR\n invalid directory path");
		        	exit(2);
				}

            	//is a directory
            	if (S_ISDIR(fileMetadata.st_mode)) { // it is a directory
		        	// list directory's contents
		        		printf("SUCCESS\n");
		            	listDir(dir_path, has_recursive, has_perm, has_size, value);
	            } else {
		            	printf("ERROR\n invalid directory path\n");
		            	exit(3);
	            }
			}
            
		}
        
		//2.4 identify and parse section files
		if (strcmp(argv[1], "parse") == 0) {
    		char *file_path = NULL;

    		for(int i = 2; i < argc; i++) {
        		if(strncmp(argv[i], "path=", 5) == 0){
            		file_path = argv[i] + 5;
        		}
    		}

    		if (file_path != NULL) {
        		parse(file_path, 1);
    		}
		}

		//2.5 working with sections
		if (strcmp(argv[1], "extract") == 0){
			char *file_path = NULL;
			int section = 0;
			int line = 0;
			int has_path = 0;
			int has_section = 0;
			int has_line = 0;
			for (int i = 2; i < argc; i++){
				if (strncmp(argv[i], "path=", 5) == 0){
					file_path = argv[i] + 5;
					has_path = 1;
				}
				else if (strncmp(argv[i], "section=", 8) == 0){
					section = atol(argv[i] + 8);
					has_section = 1;
				}
				else if (strncmp(argv[i], "line=", 5)  == 0){
					line = atol(argv[i] + 5);
					has_line = 1;
				}
			}

			if(has_path == 1 && has_section == 1 && has_line == 1){
				if (file_path != NULL) {
        			extract(file_path, section, line);
    			}
			}else {
    			printf("ERROR\ninvalid extract arguments\n");
			}


		}
    
		//2.6 section filtering
		if (strcmp(argv[1], "findall") == 0){
			int has_path = 0;
			char *dir_path = NULL;
			if (argc >= 3 && strncmp(argv[2], "path=", 5) == 0){
				dir_path = argv[2] + 5;
				has_path = 1;
			}

			if (has_path == 1){
				//check if really a directory
            	struct stat fileMetadata;
	        	if (stat(dir_path, &fileMetadata) < 0) {  // get info 
		        	printf("ERROR\ninvalid directory path");
		        	exit(2);
				}

            	//is a directory
            	if (S_ISDIR(fileMetadata.st_mode)) { // it is a directory
		        	// list directory's contents
		        		printf("SUCCESS\n");
		            	findall(dir_path);
	            } else {
		            	printf("ERROR\ninvalid directory path\n");
		            	exit(3);
	            }
			}
		}
	}
    return 0;
}
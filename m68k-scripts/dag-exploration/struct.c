struct MyStruct {
  int x, y;
  int output;
};

void add_loaned(struct MyStruct *structure) {
  structure->output = structure->x + structure->y;  
}  

int main() {
  struct MyStruct structure;
  structure.x = 1;
  structure.y = 2;
  add_loaned(&structure);
  return structure.output;  
}  
